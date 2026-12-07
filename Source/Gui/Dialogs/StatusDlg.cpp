/*

    Uptooda - free application for uploading images/files to the Internet

    Copyright 2007-2025 Sergey Svistunov (zenden2k@gmail.com)

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

*/

#include "StatusDlg.h"

#include <future>
#include <optional>
#include <utility>

#include "Core/Utils/CoreUtils.h"
#include "Core/i18n/Translator.h"
#include "Gui/GuiTools.h"
#include "atlheaders.h"

struct CStatusDlg::TaskState {
    struct ProgressUpdate {
        int Position;
        int Maximum;
        std::string Status;
    };

    std::mutex Mutex;
    std::optional<ProgressUpdate> Progress;
    std::promise<BackgroundTaskResult> Completion;
    std::future<BackgroundTaskResult> Result = Completion.get_future();
};

CStatusDlg::CStatusDlg(PrivateToken, std::shared_ptr<BackgroundTask> task) :
    canBeStopped_(true), task_(std::move(task)) {
}

CStatusDlg::CStatusDlg(PrivateToken, bool canBeStopped) : canBeStopped_(canBeStopped) {
}

void CStatusDlg::init() {
    if (!task_) {
        return;
    }

    // Keep callbacks independent of the dialog and its window lifetime.
    taskState_ = std::make_shared<TaskState>();
    taskFinishedConnection_ = task_->onTaskFinished.connect(
        [state = taskState_](BackgroundTask*, BackgroundTaskResult result) { state->Completion.set_value(result); });
    taskProgressConnection_
        = task_->onProgress.connect([state = taskState_](BackgroundTask*, int pos, int max, const std::string& status) {
              std::lock_guard lock(state->Mutex);
              state->Progress.emplace(pos, max, status);
          });
}

CStatusDlg::~CStatusDlg() {
}

LRESULT CStatusDlg::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    CenterWindow(GetParent());
    progressBar_ = GetDlgItem(IDC_PROGRESSBAR);
    needStop_ = false;

    SetWindowTitle(TR("Process Status"));

    updateInfo();

    SetTimer(kUpdateTimer, 500);
    TRC(IDCANCEL, "Stop");
    ::ShowWindow(GetDlgItem(IDCANCEL), canBeStopped_ ? SW_SHOW : SW_HIDE);
    titleFont_ = GuiTools::MakeLabelBold(GetDlgItem(IDC_TITLE));

    progressBar_.ShowWindow(SW_SHOW);
    progressBar_.SetMarquee(TRUE);

    if (taskState_) {
        SetTimer(TASK_UPDATE_TIMER, 100);
        updateTaskStatus();
    }
    return 1; // Let the system set the focus
}

LRESULT CStatusDlg::OnClickedCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled) {
    needStop_ = true;

    if (task_) {
        task_->cancel();
    }
    KillTimer(kUpdateTimer);

    return 0;
}

void CStatusDlg::SetInfo(const CString& title, const CString& text) {
    std::lock_guard lock(infoMutex_);
    title_ = title;
    text_ = text;
}

LRESULT CStatusDlg::OnTimer(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    if (wParam == TASK_UPDATE_TIMER) {
        updateTaskStatus();
        return 0;
    }

    if (!IsWindowVisible() && !needStop_) {
        ShowWindow(SW_SHOW);
    }

    if (!task_) {
        updateInfo();
        if (processFinished_) {
            EndDialog(IDOK);
        }
    }
    return 0;
}

void CStatusDlg::SetWindowTitle(const CString& WindowTitle) {
    SetWindowText(WindowTitle);
}

bool CStatusDlg::NeedStop() const {
    return needStop_;
}

void CStatusDlg::Hide() {
    KillTimer(kUpdateTimer);
    ShowWindow(SW_HIDE);
    needStop_ = false;
}

int CStatusDlg::executeTask(HWND parent, int timeoutMs) {
    if (!task_) {
        return IDCANCEL;
    }

    try {
        ServiceLocator::instance()->taskDispatcher()->postTask(task_);
    }
    catch (const std::exception& e) {
        LOG(ERROR) << "Task execution failed: " << e.what();
        return IDCANCEL;
    }

    try {
        auto& result = taskState_->Result;
        if (result.wait_for(std::chrono::milliseconds(timeoutMs)) == std::future_status::ready) {
            // Task completed quickly - no dialog needed
            return result.get() == BackgroundTaskResult::Success ? IDOK : IDCANCEL;
        }
    }
    catch (const std::exception& e) {
        LOG(ERROR) << "Wait on task failed: " << e.what();
        return IDCANCEL;
    }

    // Task is taking long - show dialog
    return DoModal(parent);
}

std::shared_ptr<CStatusDlg> CStatusDlg::create(std::shared_ptr<BackgroundTask> task) {
    auto result = std::make_shared<CStatusDlg>(PrivateToken { }, std::move(task));
    result->init();
    return result;
}

std::shared_ptr<CStatusDlg> CStatusDlg::create(bool canBeStopped /*= true*/) {
    return std::make_shared<CStatusDlg>(PrivateToken { }, canBeStopped);
}

void CStatusDlg::updateInfo() {
    CString title;
    CString text;
    {
        std::lock_guard lock(infoMutex_);
        title = title_;
        text = text_;
    }
    updateTitle(title);
    updateText(text);
}

void CStatusDlg::updateTaskStatus() {
    auto& result = taskState_->Result;
    if (!result.valid()) {
        return;
    }

    if (result.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
        KillTimer(TASK_UPDATE_TIMER);
        KillTimer(kUpdateTimer);
        EndDialog(result.get() == BackgroundTaskResult::Success ? IDOK : IDCANCEL);
        return;
    }

    std::optional<TaskState::ProgressUpdate> progress;
    {
        std::lock_guard lock(taskState_->Mutex);
        progress.swap(taskState_->Progress);
    }
    if (!progress) {
        return;
    }

    updateTitle(U2W(progress->Status));
    const auto style = progressBar_.GetStyle();
    const bool marquee = progress->Position < 0;
    if (marquee != ((style & PBS_MARQUEE) != 0)) {
        progressBar_.SetMarquee(FALSE);
        progressBar_.SetWindowLong(GWL_STYLE, marquee ? style | PBS_MARQUEE : style & ~PBS_MARQUEE);
        progressBar_.SetMarquee(marquee);
    }
    if (!marquee) {
        progressBar_.SetRange(0, progress->Maximum);
        progressBar_.SetPos(progress->Position);
    }
}

void CStatusDlg::updateTitle(const CString& title) {
    if (!IsWindow() || actualTitle_ == title) {
        return;
    }
    actualTitle_ = title;
    SetDlgItemText(IDC_TITLE, title);
}

void CStatusDlg::updateText(const CString& text) {
    if (!IsWindow() || actualText_ == text) {
        return;
    }
    actualText_ = text;
    SetDlgItemText(IDC_TEXT, text);
}

void CStatusDlg::ProcessFinished() {
    processFinished_ = true;
}
