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

#include "VideoGrabberPage.h"

#include <boost/format.hpp>

#include "Core/CommonDefs.h"
#include "Video/VideoGrabber.h"
#include "Core/Images/GdiPlusImage.h"
#include "Gui/Dialogs/SettingsDlg.h"

#include "Func/WinUtils.h"
#ifdef IU_ENABLE_MEDIAINFO
#include "Func/MediaInfoHelper.h"
#include "MediaInfoDlg.h"
#endif
#include "Core/Settings/WtlGuiSettings.h"
#include "Gui/GuiTools.h"
#include "Core/Utils/CryptoUtils.h"
#include "Core/Logging.h"
#include "Core/Utils/StringUtils.h"
#include "Core/Images/Utils.h"
#include "Core/ServiceLocator.h"
#include "Gui/Dialogs/WizardDlg.h"
#include "Gui/Components/MyFileDialog.h"
#include "Core/AppRuntimeInfo.h"
#include "Func/ImageGenerator.h"
#include "Func/MyUtils.h"

CVideoGrabberPage::CVideoGrabberPage(UploadEngineManager* uploadEngineManager)
{
	Terminated = true;
    grabbedFramesCount = 0;
    uploadEngineManager_ = uploadEngineManager;
    ThumbsView.SetDeletePhysicalFiles(true);
    NumOfFrames = 0;
    CanceledByUser = false;
    MainDlg = nullptr;
}

bool CVideoGrabberPage::SetFileName(LPCTSTR FileName)
{
    fileName_ = FileName;
    fileEdit_.SetWindowText(fileName_);
    return false;
}

LRESULT CVideoGrabberPage::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    WtlGuiSettings& Settings = *ServiceLocator::instance()->settings<WtlGuiSettings>();
    PageWnd = m_hWnd;
    DoDataExchange(FALSE);

    frameCountUpDownCtrl_.SetRange(1, 100);

    SetDlgItemInt(IDC_NUMOFFRAMESEDIT, Settings.VideoSettings.NumOfFrames);

    TRC(IDC_EXTRACTFRAMES, "Extracting frames from video");
    TRC(IDC_SELECTVIDEO, "Browse...");

    TRC(IDC_PATHTOFILELABEL, "Filename:");
    TRC(IDCANCEL, "Stop");
    TRC(IDC_FRAMELABEL, "Number of frames:");
    TRC(IDC_MULTIPLEFILES, "Separate frames");
    TRC(IDC_SAVEASONE, "Mosaic");
    TRC(IDC_SAVEAS, "Save as:");
    TRC(IDC_GRAB, "Grab");
    TRC(IDC_FILEINFOBUTTON, "File information");
    TRC(IDC_OPTIONSBUTTON, "Options");

    optionsButton_.SetButtonStyle(BS_SPLITBUTTON);

    videoEngines_ = CommonGuiSettings::VideoEngines;
    if (!CommonGuiSettings::IsFFmpegAvailable()) {
        videoEngines_.erase(std::remove(videoEngines_.begin(), videoEngines_.end(), CommonGuiSettings::VideoEngineFFmpeg), videoEngines_.end());
    }
    // Sort video engines alphabetically
    std::sort(videoEngines_.begin(), videoEngines_.end(), [](auto& l, auto& r) {
        int res = IuStringUtils::StrCaseInsensitiveCompare(l, r);
        return res < 0;
    });

    int i = 0;
    for (const auto& engine : videoEngines_) {
        if (Settings.VideoSettings.Engine == engine) {
            currentVideoEngine = i;
        }
        i++;
    }

    fileEdit_.SetWindowText(fileName_);

    SendDlgItemMessage(IDC_MULTIPLEFILES, BM_SETCHECK, BST_CHECKED);
    SendDlgItemMessage(IDC_SAVEASONE, BM_SETCHECK, BST_UNCHECKED);

    ::ShowWindow(GetDlgItem(IDC_STOP), SW_HIDE);
    ::ShowWindow(GetDlgItem(IDC_PROGRESSBAR), SW_HIDE);
    ThumbsView.SubclassWindow(GetDlgItem(IDC_THUMBLIST));
    ThumbsView.Init(files_);
    ThumbsView.SetOnItemCountChanged([this](CThumbsView*, bool) { CheckEnableNext(); });

    /*toolTipCtrl_ = GuiTools::CreateToolTipForWindow(GetDlgItem(IDC_VIDEOENGINECOMBO),
        TR("Video engine which is used to extract frames from a video file."));
    */
    return 1;  // Let the system set the focus
}

LRESULT CVideoGrabberPage::OnClickedCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled)
{
    if (!Terminated) {
        if(videoGrabber_) {
            videoGrabber_->abort();
        }

        CanceledByUser = true;
    }

    return 0;
}

LRESULT CVideoGrabberPage::OnBnClickedGrab(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
{
    auto* settings = ServiceLocator::instance()->settings<WtlGuiSettings>();

    SetGrabbingStatusText(_T(""));

    CString fileName = GuiTools::GetDlgItemText(m_hWnd, IDC_FILEEDIT);
    if ( fileName.IsEmpty() ) {
        return 0;
    }

    if ( !WinUtils::FileExists(fileName ) ) {
        LOG(ERROR) << str(boost::wformat(TR("File doesn't exist:\n%s")) % fileName.GetString());
        return 0;
    }

    WizardDlg->setLastVideoFile(fileName);
    grabbedFramesCount = 0;
    Terminated = false;

    ::ShowWindow(GetDlgItem(IDC_FRAMELABEL), SW_HIDE);
    ::ShowWindow(GetDlgItem(IDC_NUMOFFRAMESEDIT), SW_HIDE);
    ::ShowWindow(GetDlgItem(IDC_UPDOWN), SW_HIDE);
    optionsButton_.ShowWindow(SW_HIDE);

    ::ShowWindow(GetDlgItem(IDCANCEL), SW_SHOW);

    ::EnableWindow(GetDlgItem(IDC_GRAB), 0);
    ::EnableWindow(GetDlgItem(IDC_FILEEDIT), 0);
    ::EnableWindow(GetDlgItem(IDC_SELECTVIDEO), 0);
    ::ShowWindow(GetDlgItem(IDC_PROGRESSBAR), SW_SHOW);

    SetNextCaption(TR("Next >"));
    EnableNext(false);
    EnablePrev(false);
    EnableExit(false);
    TRC(IDC_STOP, "Stop");

    NumOfFrames = GetDlgItemInt(IDC_NUMOFFRAMESEDIT);
    if (NumOfFrames < 1)
        NumOfFrames = 5;
    SendDlgItemMessage(IDC_PROGRESSBAR, PBM_SETPOS, 0);

    SendDlgItemMessage(IDC_PROGRESSBAR, PBM_SETRANGE, 0, MAKELPARAM(0, NumOfFrames*10));
    CanceledByUser = false;

    snapshotsFolder_.Empty();

    GrabBitmaps(fileName);

    return 0;
}

bool CVideoGrabberPage::OnAddImage(Gdiplus::Bitmap *bm, CString title)
{
    using namespace Gdiplus;
    auto* settings = ServiceLocator::instance()->settings<WtlGuiSettings>();
    CString fileNameBuffer;

    SetGrabbingStatusText(str(IuStringUtils::FormatWide(TR("Extracting frame %1%")) % title.GetString()).c_str());

    if (deinterlace_)
    {
        int iwidth = bm->GetWidth();
        int iheight = bm->GetHeight();
        int halfheight = iheight / 2;
        Graphics g(m_hWnd, true);
        Bitmap BackBuffer (iwidth,  halfheight, &g);
        Graphics gr(&BackBuffer);
        gr.SetInterpolationMode(InterpolationModeHighQualityBicubic );
        gr.DrawImage(bm, 0, 0, iwidth, halfheight);
        Graphics gr2(bm);
        gr2.SetInterpolationMode(InterpolationModeHighQualityBicubic );
        gr2.DrawImage(&BackBuffer, 0, 0, iwidth, iheight);
    }

    CString videoFile = GuiTools::GetDlgItemText(m_hWnd, IDC_FILEEDIT);

    if ( snapshotsFolder_.IsEmpty() ) {
        if ( !settings->VideoSettings.SnapshotsFolder.IsEmpty() ) {
            CString path = settings->VideoSettings.SnapshotsFolder + "\\" + settings->VideoSettings.SnapshotFileTemplate;
            CString snapshotsFolderTemplate = Utf8ToWCstring( IuCoreUtils::ExtractFilePath(WCstringToUtf8(path)) );

            snapshotsFolder_ = GenerateFileNameFromTemplate(snapshotsFolderTemplate, 1, CPoint(bm->GetWidth(),bm->GetHeight()), videoFile);
            std::string snapshotsFolderUtf8 = WCstringToUtf8(snapshotsFolder_);

            if ( !IuCoreUtils::DirectoryExists(snapshotsFolderUtf8) ) {
                if ( !IuCoreUtils::CreateDir(snapshotsFolderUtf8) ) {
                    CString logMessage;
                    CString lastError = WinUtils::GetLastErrorAsString();
                    logMessage.Format(_T("Could not create folder '%s'.\r\n%s"), snapshotsFolder_.GetString(), lastError.GetString());
                    ServiceLocator::instance()->logger()->write(ILogger::logError, _T("Video Grabber"), logMessage, L"", videoFile);
                    snapshotsFolder_ = AppRuntimeInfo::instance()->tempDirectoryW();
                }
            }
        }
        if (snapshotsFolder_.IsEmpty()) {
            snapshotsFolder_ = AppRuntimeInfo::instance()->tempDirectoryW();
        }
    }

    CString wOutDir;
    if ( IuCoreUtils::DirectoryExists(WCstringToUtf8(snapshotsFolder_)) ) {
        wOutDir = snapshotsFolder_;
    } else {
        LOG(ERROR) << "Directory '" << snapshotsFolder_ << "' does not exist.";
    }

    CString snapshotFileTemplate = Utf8ToWCstring( IuCoreUtils::ExtractFileNameNoExt(WCstringToUtf8(settings->VideoSettings.SnapshotFileTemplate)) );

    CString outFilename = GenerateFileNameFromTemplate(snapshotFileTemplate, grabbedFramesCount + 1,CPoint(bm->GetWidth(),bm->GetHeight()), videoFile);

    try {
        if (ImageUtils::MySaveImage(bm, outFilename, fileNameBuffer, ImageUtils::sifPNG, 100, !wOutDir.IsEmpty() ? wOutDir.GetString() : nullptr)) {
            ThumbsView.AddImage(fileNameBuffer, title, false, bm);
            grabbedFramesCount++;
        }
    } catch (const std::exception& ex) {
        LOG(ERROR) << "Failed to save image " << outFilename << std::endl << ex.what();
    }

    return true;
}

bool CVideoGrabberPage::SetGrabbingStatusText(LPCTSTR String)
{
    ErrorStr = String;
    SetDlgItemText(IDC_GRABINFOLABEL, String);
    return false;
}

int CVideoGrabberPage::ThreadTerminated()
{
    Terminated = true;

    ::EnableWindow(GetDlgItem(IDC_GRAB), 1);

    ::ShowWindow(GetDlgItem(IDC_STOP), SW_HIDE);
    ::ShowWindow(GetDlgItem(IDC_PROGRESSBAR), SW_HIDE);
    if (CanceledByUser)
        SetGrabbingStatusText(TR("Video frame extraction was stopped by the user."));

    ::ShowWindow(GetDlgItem(IDC_FRAMELABEL), SW_SHOW);
    ::ShowWindow(GetDlgItem(IDC_NUMOFFRAMESEDIT), SW_SHOW);
    ::ShowWindow(GetDlgItem(IDC_UPDOWN), SW_SHOW);
    optionsButton_.ShowWindow(SW_SHOW);
    CheckEnableNext();
    ::EnableWindow(GetDlgItem(IDC_FILEEDIT), 1);
    ::EnableWindow(GetDlgItem(IDC_SELECTVIDEO), 1);

    EnablePrev();
    EnableExit();
    return 0;
}

LRESULT CVideoGrabberPage::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    return 0;
}

LRESULT CVideoGrabberPage::onMyDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL&) {
    ThumbsView.PostMessage(WM_MY_DPICHANGED, wParam, lParam);
    return 0;
}

LRESULT CVideoGrabberPage::OnBnClickedGrabberparams(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
{
    CSettingsDlg dlg(CSettingsDlg::spVideo, uploadEngineManager_);
    dlg.DoModal(m_hWnd);
    return 0;
}

bool CVideoGrabberPage::GenPicture(CString& outFileName) {
    std::vector<ImageGeneratorTask::FileItem> items;
    for (size_t i = 0; i < files_.getFileCount(); ++i) {
        const auto& item = files_[i];
        items.emplace_back(item.FileName, item.VirtualFileName);
    }
    CString mediaFile = GuiTools::GetDlgItemText(m_hWnd, IDC_FILEEDIT);
    auto task
        = std::make_shared<ImageGeneratorTask>(std::move(items), ThumbsView.maxwidth, ThumbsView.maxheight, mediaFile);
    auto dlg = CStatusDlg::create(task);
    if (dlg->executeTask(m_hWnd, 0) != IDOK || task->result() != BackgroundTaskResult::Success) {
        return false;
    }

    outFileName = task->outFileName();
    return !outFileName.IsEmpty();
}

LRESULT CVideoGrabberPage::OnBnClickedBrowseButton(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
{
    auto* settings = ServiceLocator::instance()->settings<WtlGuiSettings>();
    IMyFileDialog::FileFilterArray filters {
        { TR("Video files"), PrepareVideoDialogFilters()},
        { TR("All files"), _T("*.*") }
    };

    auto dlg = MyFileDialogFactory::createFileDialog(m_hWnd, settings->VideoFolder, TR("Choose video file"), filters, false);
    if (dlg->DoModal(m_hWnd) != IDOK) {
        return 0;
    }

    fileEdit_.SetWindowText(dlg->getFile());
    settings->VideoFolder = dlg->getFolderPath();

    return 0;
}

int CVideoGrabberPage::GrabBitmaps(const CString& szFile )
{
    auto* settings = ServiceLocator::instance()->settings<WtlGuiSettings>();
    std::string videoEngine = settings->VideoSettings.Engine;

    if (videoEngine == WtlGuiSettings::VideoEngineAuto) {
        videoEngine = WtlGuiSettings::IsFFmpegAvailable() ? WtlGuiSettings::VideoEngineFFmpeg : WtlGuiSettings::VideoEngineDirectshow2;
    }
    VideoGrabber::VideoEngine engine = VideoGrabber::veAuto;
#ifdef IU_ENABLE_FFMPEG
    if (videoEngine == WtlGuiSettings::VideoEngineFFmpeg) {
        engine = VideoGrabber::veAvcodec;
    } else
#endif
    if (videoEngine == WtlGuiSettings::VideoEngineDirectshow2 || videoEngine == WtlGuiSettings::VideoEngineDirectshow) {
        engine = VideoGrabber::veDirectShow2;
    } else if (videoEngine == WtlGuiSettings::VideoEngineMediaFoundation) {
        engine = VideoGrabber::veMediaFoundation;
    }

    settings->VideoSettings.NumOfFrames = NumOfFrames;

    videoGrabber_ = std::make_unique<VideoGrabber>();
    videoGrabber_->setFrameCount(NumOfFrames);
    videoGrabber_->setSeekToKeyFrame(settings->VideoSettings.SeekToKeyFrame);
    videoGrabber_->setCorrectAspectRatio(settings->VideoSettings.CorrectAspectRatio);

    videoGrabber_->setOnFrameGrabbed([this](auto && PH1, auto && PH2, auto && PH3){
        OnFrameGrabbed(std::forward<decltype(PH1)>(PH1), std::forward<decltype(PH2)>(PH2), std::forward<decltype(PH3)>(PH3));
    });
    videoGrabber_->setOnFinished([this](auto && PH1)
    {
        OnFrameGrabbingFinished(std::forward<decltype(PH1)>(PH1));
    });

    videoGrabber_->setVideoEngine(engine);
    videoGrabber_->grab(W2U(szFile));
    return 0;
}

bool CVideoGrabberPage::OnShow()
{
    SetNextCaption(TR("Grab"));
    fileEdit_.SetWindowText(fileName_);
#ifdef IU_ENABLE_MEDIAINFO
    ::ShowWindow(GetDlgItem(IDC_FILEINFOBUTTON), MediaInfoHelper::IsMediaInfoAvailable() ? SW_SHOW : SW_HIDE);
#endif
    SetGrabbingStatusText(_T(""));
    ThumbsView.MyDeleteAllItems();
    EnableNext(true);
    ShowPrev();
    ShowNext();
    EnablePrev();
    EnableExit();
    ::SetFocus(GetDlgItem(IDC_GRAB));
    return true;
}

void CVideoGrabberPage::OnFrameGrabbed(const std::string& timeStr, int64_t, std::shared_ptr<AbstractImage> img) {
    auto image = std::dynamic_pointer_cast<GdiPlusImage>(img);
    if (!image)
    {
        LOG(ERROR) << "image is null";
        return;
    }
    Gdiplus::Bitmap* bm = image->getBitmap();
    if (bm)
    {
        SendDlgItemMessage(IDC_PROGRESSBAR, PBM_SETPOS, (grabbedFramesCount + 1) * 10);
        OnAddImage(bm, Utf8ToWCstring(timeStr));
    }
}

void CVideoGrabberPage::OnFrameGrabbingFinished(bool success)
{
    ThreadTerminated();

    if (!CanceledByUser) {
        SetGrabbingStatusText(success ? TR("Video frame extraction is complete.")
                                      : TR("An error occurred while extracting video frames."));
    }
}

void CVideoGrabberPage::optionsButtonClicked() {
    RECT rc {};
    optionsButton_.GetWindowRect(&rc);
    POINT menuOrigin { rc.left, rc.bottom };

    CMenu videoEngineMenu;
    videoEngineMenu.CreatePopupMenu();
    int i = 0;
    for (const auto& engine : videoEngines_) {
        videoEngineMenu.AppendMenu(
            MF_STRING | MFT_RADIOCHECK | (currentVideoEngine == i ? MF_CHECKED : MF_UNCHECKED),
            ID_VIDEOENGINEFIRST + i, U2W(engine)
        );
        i++;
    }

    CMenu popupMenu;
    popupMenu.CreatePopupMenu();
    popupMenu.AppendMenu(MF_STRING, videoEngineMenu, TR("Video backend"));
    popupMenu.AppendMenu(MF_STRING | (deinterlace_ ? MF_CHECKED : MF_UNCHECKED), ID_DEINTERLACE, TR("Deinterlace"));
    const auto& videoSettings = ServiceLocator::instance()->settings<WtlGuiSettings>()->VideoSettings;
    popupMenu.AppendMenu(MF_STRING | (videoSettings.SeekToKeyFrame ? MF_CHECKED : MF_UNCHECKED), ID_SEEK_TO_KEY_FRAME,
                         TR("Seek to keyframes only"));
    popupMenu.AppendMenu(MF_STRING | (videoSettings.CorrectAspectRatio ? MF_CHECKED : MF_UNCHECKED),
                         ID_CORRECT_ASPECT_RATIO, TR("Correct video aspect ratio"));
    popupMenu.AppendMenu(MF_STRING, ID_VIDEOSETTINGS, TR("Additional options..."));
    popupMenu.AppendMenu(MF_SEPARATOR);
    bool enableOpenFolderMenuItem = IuCoreUtils::DirectoryExists(W2U(snapshotsFolder_));
    popupMenu.AppendMenu(MF_STRING | (enableOpenFolderMenuItem ? MF_ENABLED : MF_DISABLED), ID_OPENFOLDER, TR("Open folder with frames"));

    TPMPARAMS excludeArea;
    ZeroMemory(&excludeArea, sizeof(excludeArea));
    excludeArea.cbSize = sizeof(excludeArea);
    excludeArea.rcExclude = rc;
    popupMenu.TrackPopupMenuEx(TPM_LEFTALIGN | TPM_LEFTBUTTON, menuOrigin.x, menuOrigin.y, m_hWnd, &excludeArea);
}

void CVideoGrabberPage::CheckEnableNext() {
    const bool outputSelected = SendDlgItemMessage(IDC_MULTIPLEFILES, BM_GETCHECK) == BST_CHECKED
        || SendDlgItemMessage(IDC_SAVEASONE, BM_GETCHECK) == BST_CHECKED;
    EnableNext(ThumbsView.GetItemCount() > 0 && outputSelected && ::IsWindowEnabled(GetDlgItem(IDC_GRAB)));
}

bool CVideoGrabberPage::OnNext() {
    int n = ThumbsView.GetItemCount();
    if (n < 1) {
        SendDlgItemMessage(IDC_GRAB, BM_CLICK);
        return false;
    }

    const bool addFrames = SendDlgItemMessage(IDC_MULTIPLEFILES, BM_GETCHECK) == BST_CHECKED;
    const bool addMosaic = SendDlgItemMessage(IDC_SAVEASONE, BM_GETCHECK) == BST_CHECKED;
    if (!addFrames && !addMosaic) {
        return false;
    }

    CString mosaicFileName;
    if (addMosaic && !GenPicture(mosaicFileName)) {
        return false;
    }

    WizardDlg->CreatePage(CWizardDlg::wpMainPage);
    auto* mainDlg = WizardDlg->getPage<CMainDlg>(CWizardDlg::wpMainPage);

    if (addFrames) {
        for (int i = 0; i < n; i++) {
            LPCTSTR filename = ThumbsView.GetFileName(i);
            if (filename && *filename) {
                mainDlg->AddToFileList(filename);
            }
        }
    }
    if (addMosaic) {
        if (!mainDlg->AddToFileList(mosaicFileName, L"", true, nullptr, true)) {
            return false;
        }
        WizardDlg->setNextPage(CWizardDlg::wpMainPage);
    }

    // Reset selection in the thumbs view
    mainDlg->fileListView_.SelectItem(-1);

    ThumbsView.MyDeleteAllItems();
    auto* settings = ServiceLocator::instance()->settings<WtlGuiSettings>();
    settings->VideoSettings.NumOfFrames = GetDlgItemInt(IDC_NUMOFFRAMESEDIT);

    return true;
}

LRESULT CVideoGrabberPage::onOutputOptionClicked(WORD, WORD, HWND, BOOL&) {
    if (ThumbsView.GetItemCount() > 0) {
        CheckEnableNext();
    }
    return 0;
}

LRESULT CVideoGrabberPage::OnBnClickedFileinfobutton(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
{
#ifdef IU_ENABLE_MEDIAINFO
    CMediaInfoDlg dlg;
    CString fileName;
    fileEdit_.GetWindowText(fileName);
    dlg.ShowInfo(m_hWnd, fileName);
#endif
    return 0;
}

CString CVideoGrabberPage::GenerateFileNameFromTemplate(const CString& templateStr, int index, const CPoint& size, const CString& originalName)
{
    std::mt19937 mt_{ std::random_device{}() };
    std::uniform_int_distribution<int> dist(0, 100);

    CString result = templateStr;
    time_t t = time(nullptr);
    tm* timeinfo = localtime ( &t );
    CString indexStr;
    CString day, month, year;
    CString hours, seconds, minutes;
    std::string originalNameUtf8  = WCstringToUtf8(originalName);
    CString fileName = Utf8ToWCstring(IuCoreUtils::ExtractFileName(originalNameUtf8));
    CString fileNameNoExt = Utf8ToWCstring(IuCoreUtils::ExtractFileNameNoExt(originalNameUtf8));
    indexStr.Format(_T("%03d"), index);

    CString md5 = Utf8ToWstring(IuCoreUtils::CryptoUtils::CalcMD5HashFromString(WCstringToUtf8(WinUtils::IntToStr(GetTickCount() + dist(mt_))))).c_str();
    CString uid = md5.Mid(5,6);
    result.Replace(_T("%md5%"), md5);
    result.Replace(_T("%uid%"), uid);
    result.Replace(_T("%cx%"), WinUtils::IntToStr(size.x));
    result.Replace(_T("%cy%"), WinUtils::IntToStr(size.y));
    year.Format(_T("%04d"), 1900 + timeinfo->tm_year);
    month.Format(_T("%02d"), timeinfo->tm_mon + 1);
    day.Format(_T("%02d"), timeinfo->tm_mday);
    hours.Format(_T("%02d"), timeinfo->tm_hour);
    seconds.Format(_T("%02d"), timeinfo->tm_sec);
    minutes.Format(_T("%02d"), timeinfo->tm_min);
    result.Replace(_T("%y%"), year);
    result.Replace(_T("%m%"), month);
    result.Replace(_T("%d%"), day);
    result.Replace(_T("%h%"), hours);
    result.Replace(_T("%n%"), minutes);
    result.Replace(_T("%s%"), seconds);
    result.Replace(_T("%i%"), indexStr);
    result.Replace(_T("%fe%"),fileName);
    result.Replace(_T("%f%"), fileNameNoExt);
    return result;
}

LRESULT CVideoGrabberPage::OnOpenFolder(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
    WinUtils::ShellOpenFileOrUrl(snapshotsFolder_, m_hWnd);
    return 0;
}

LRESULT CVideoGrabberPage::OnBnClickedOptions(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled) {
    optionsButtonClicked();
    return 0;
}

LRESULT CVideoGrabberPage::OnBnDropdownOptions(int idCtrl, LPNMHDR pnmh, BOOL& bHandled) {
    optionsButtonClicked();
    return 0;
}

LRESULT CVideoGrabberPage::OnDeinterlace(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled) {
    deinterlace_ = !deinterlace_;
    return 0;
}

LRESULT CVideoGrabberPage::OnMenuVideoEngine(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled) {
    int index = wID - ID_VIDEOENGINEFIRST;
    if (index < 0 || index >= videoEngines_.size()) {
        return 0;
    }
    currentVideoEngine = index;
    auto* settings = ServiceLocator::instance()->settings<WtlGuiSettings>();
    settings->VideoSettings.Engine = videoEngines_[index];
    return 0;
}

LRESULT CVideoGrabberPage::onSeekToKeyFrame(WORD, WORD, HWND, BOOL&) {
    auto& videoSettings = ServiceLocator::instance()->settings<WtlGuiSettings>()->VideoSettings;
    videoSettings.SeekToKeyFrame = !videoSettings.SeekToKeyFrame;
    return 0;
}

LRESULT CVideoGrabberPage::onCorrectAspectRatio(WORD, WORD, HWND, BOOL&) {
    auto& videoSettings = ServiceLocator::instance()->settings<WtlGuiSettings>()->VideoSettings;
    videoSettings.CorrectAspectRatio = !videoSettings.CorrectAspectRatio;
    return 0;
}
