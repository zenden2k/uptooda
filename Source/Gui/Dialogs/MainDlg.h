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

#ifndef IU_GUI_MAINDLG_H
#define IU_GUI_MAINDLG_H

#pragma once

#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "atlheaders.h"
#include "Gui/Controls/MyImage.h"
#include "VideoGrabberPage.h"
#include "Gui/Controls/ThumbsView.h"
#include "Gui/CommonDefines.h"
#include "Gui/FileList.h"

class WinServerIconCache;

class CMainDlg : public CDialogImpl<CMainDlg>, public CWizardPage, public CMessageFilter {
public:
    enum { IDD = IDD_MAINDLG };
    enum { MENUITEM_COPYFILEASDATAURI = 5000, MENUITEM_COPYFILEASDATAURIHTML,
        // Menu shown when no item selected
        MENUITEM_PASTE, MENUITEM_ADDIMAGES, MENUITEM_ADDFILES, MENUITEM_ADDFOLDER, MENUITEM_DELETEALL,
        // Menu for files
        MENUITEM_VIEW, MENUITEM_OPENINDEFAULTVIEWER, MENUITEM_EDIT, MENUITEM_EDITINEXTERNALEDITOR, MENUITEM_PRINT,
        MENUITEM_EXTRACTFRAMES,
        MENUITEM_FILEINFO,
        MENUITEM_OPENINFOLDER,
        MENUITEM_SAVEAS,
        MENUITEM_COPYFILETOCLIPBOARD,
        MENUITEM_COPYFILEPATH,
        MENUITEM_RENAME,
        MENUITEM_SEARCHBYIMG_START = 6000,
        MENUITEM_SEARCHBYIMG_END = 6099,
        MENUITEM_DELETE,
        MENUITEM_PROPERTIES,
        MENUITEM_OPENWITH
    };
    enum { kStatusTimer = 1 };
    explicit CMainDlg(WinServerIconCache* iconCache);
    BEGIN_MSG_MAP(CMainDlg)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
        MESSAGE_HANDLER(WM_CONTEXTMENU, OnContextMenu)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        MESSAGE_HANDLER(WM_MY_DPICHANGED, OnMyDpiChanged)
        MESSAGE_HANDLER(MYWM_ENABLEDROPTARGET, OnEnableDropTarget)
        COMMAND_ID_HANDLER(MENUITEM_DELETE, OnDelete)
        COMMAND_ID_HANDLER(MENUITEM_ADDFOLDER, OnAddFolder)
        COMMAND_ID_HANDLER(MENUITEM_EDIT, OnEdit)
        COMMAND_ID_HANDLER(MENUITEM_EDITINEXTERNALEDITOR, OnEditExternal)
        COMMAND_ID_HANDLER(MENUITEM_VIEW, OnImageView)
        COMMAND_ID_HANDLER(MENUITEM_OPENINFOLDER, OnOpenInFolder)
        COMMAND_ID_HANDLER(MENUITEM_OPENINDEFAULTVIEWER, OnOpenInDefaultViewer)
        COMMAND_ID_HANDLER(MENUITEM_OPENWITH, OnOpenWith)
        COMMAND_ID_HANDLER(MENUITEM_COPYFILETOCLIPBOARD, OnCopyFileToClipboard)
        COMMAND_ID_HANDLER(MENUITEM_PASTE, OnMenuItemPaste)
        COMMAND_ID_HANDLER(MENUITEM_ADDIMAGES,  OnBnClickedAddimages)
        COMMAND_ID_HANDLER(MENUITEM_DELETEALL,  OnBnClickedDeleteAll)
        COMMAND_ID_HANDLER(MENUITEM_SAVEAS, OnSaveAs)
        COMMAND_ID_HANDLER(MENUITEM_PRINT, OnPrintImages)
		COMMAND_ID_HANDLER(MENUITEM_EXTRACTFRAMES, OnExtractFramesFromSelectedFile)
        COMMAND_ID_HANDLER(MENUITEM_FILEINFO, OnFileInfo)
        COMMAND_ID_HANDLER(MENUITEM_COPYFILEASDATAURI, OnCopyFileAsDataUri)
        COMMAND_ID_HANDLER(MENUITEM_COPYFILEASDATAURIHTML, OnCopyFileAsDataUriHtml)
		COMMAND_ID_HANDLER(MENUITEM_COPYFILEPATH, OnCopyFilePath)
        COMMAND_ID_HANDLER(MENUITEM_RENAME, OnRename)
        COMMAND_RANGE_HANDLER(MENUITEM_SEARCHBYIMG_START, MENUITEM_SEARCHBYIMG_END, OnSearchByImage)
        COMMAND_HANDLER(IDC_DELETE, BN_CLICKED, OnDelete)
        COMMAND_HANDLER(IDC_ADDVIDEO, BN_CLICKED, OnBnClickedAddvideo)
        COMMAND_HANDLER(IDC_SCREENSHOT, BN_CLICKED, OnBnClickedScreenshot)
        COMMAND_HANDLER(IDC_PROPERTIES, BN_CLICKED, OnBnClickedProperties)
        COMMAND_ID_HANDLER(MENUITEM_PROPERTIES, OnBnClickedProperties)

        COMMAND_HANDLER(MENUITEM_DELETE, BN_CLICKED, OnBnClickedDelete)
        COMMAND_ID_HANDLER_EX(MENUITEM_ADDFILES, OnAddFiles)
        COMMAND_ID_HANDLER_EX(IDC_ADDIMAGES, OnAddFiles)
        NOTIFY_HANDLER(IDC_FILELIST, LVN_ENDLABELEDIT, OnListViewEndLabelEdit)
        NOTIFY_HANDLER(IDC_FILELIST, LVN_BEGINLABELEDIT, OnListViewBeginLabelEdit)
        REFLECT_NOTIFICATIONS()
    END_MSG_MAP()
// Handler prototypes (uncomment arguments if needed):
//    LRESULT MessageHandler(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
//    LRESULT CommandHandler(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
//    LRESULT NotifyHandler(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/)

    LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);

    LRESULT OnDestroy(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnMyDpiChanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);

    LRESULT OnContextMenu(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnEnableDropTarget(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnBnClickedScreenshot(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnBnClickedAddvideo(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnBnClickedAddimages(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnBnClickedProperties(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnBnClickedDeleteAll(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnAddFolder(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnDelete(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnEdit(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnEditExternal(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnOpenInFolder(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnOpenInDefaultViewer(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnOpenWith(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnCopyFileToClipboard(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnImageView(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnMenuItemPaste(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnSaveAs(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnCopyFileAsDataUri(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnCopyFileAsDataUriHtml(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnCopyFilePath(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnSearchByImage(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnExtractFramesFromSelectedFile(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnFileInfo(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnPrintImages(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnRename(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnTimer(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnListViewEndLabelEdit(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/);
    LRESULT OnListViewBeginLabelEdit(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/);

    BOOL FileProp();
    bool AddToFileList(LPCTSTR FileName, const CString& virtualFileName=_T(""), bool ensureVisible = false, Gdiplus::Image *Img = nullptr, bool selectItem = false);
    CString getSelectedFileName();
    int getSelectedFiles(std::vector<CString>& fileNames);
    //CUploader Uploader;
    CListViewCtrl lv;
    FileList fileList_;
    bool OnShow() override;
    void UpdateStatusLabel();
    CThumbsView fileListView_;
    CFont dialogFont_;
    LRESULT OnBnClickedDelete(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
    LRESULT OnAddFiles(WORD wNotifyCode, WORD wID, HWND hWndCtl);
    void openInDefaultProgram(CString fileName);
protected:
    bool listChanged_;
    DWORD callbackLastCallTime_;
    bool callbackLastCallType_; // selected or unselected
    CAccelerator hotkeys_;
    BOOL PreTranslateMessage(MSG* pMsg) override;
    WinServerIconCache* iconCache_;

private:
    static constexpr size_t MAX_MONITORED_EDITORS = 16;

    struct FileStamp {
        ULONGLONG LastWriteTime;
        ULONGLONG CreationTime;
        ULONGLONG Size;
        bool operator==(const FileStamp& other) const = default;
    };

    struct MonitoredEditor {
        CString FileName;
        CHandle Process;
        std::optional<FileStamp> LastStamp;
        bool RefreshPending = false;
    };

    struct EditorFileCheck {
        std::weak_ptr<MonitoredEditor> Editor;
        CString FileName;
        std::optional<FileStamp> Stamp;
    };

    static std::optional<FileStamp> getFileStamp(const CString& fileName);
    void checkExternalEditors();
    void scheduleEditorFileCheck();
    std::vector<std::shared_ptr<MonitoredEditor>> monitoredEditors_;
    std::future<std::vector<EditorFileCheck>> editorFileCheck_;
};

#endif // IU_GUI_MAINDLG_H
