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
#ifndef GUI_CONTROLS_THUMBSVIEW_H
#define GUI_CONTROLS_THUMBSVIEW_H

#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>

#include "Gui/Controls/ThumbnailCache.h"
#include "Gui/FileList.h"

#include "3rdpart/thread.h"
#include "Gui/Controls/ImageView.h"
#include "atlheaders.h"

class CThumbsView : public CWindowImpl<CThumbsView, CListViewCtrl>,
                    public CThreadImpl<CThumbsView>,
                    public CImageViewCallback {
public:
    CThumbsView();
    ~CThumbsView() override;
    DECLARE_WND_SUPERCLASS(_T("CThumbsView"), CListViewCtrl::GetWndClassName())

    BEGIN_MSG_MAP(CThumbsView)
    MESSAGE_HANDLER(WM_MBUTTONUP, OnMButtonUp)
    MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
    MESSAGE_HANDLER(WM_MY_DPICHANGED, OnMyDpiChanged)
    MSG_WM_KEYDOWN(OnKeyDown)
    REFLECTED_NOTIFY_CODE_HANDLER(LVN_BEGINDRAG, OnLvnBeginDrag)
    MESSAGE_HANDLER(WM_THUMBNAIL_READY, onThumbnailReady)
    MESSAGE_HANDLER(WM_ADD_IMAGE, onAddImage)
    REFLECTED_NOTIFY_CODE_HANDLER(LVN_GETDISPINFO, onGetDispInfo)
    REFLECTED_NOTIFY_CODE_HANDLER(NM_CUSTOMDRAW, onCustomDraw)
    REFLECTED_NOTIFY_CODE_HANDLER(LVN_ODSTATECHANGED, onOwnerDataStateChanged)
    REFLECTED_NOTIFY_CODE_HANDLER(LVN_ITEMCHANGED, OnItemChanged)
    REFLECTED_NOTIFY_CODE_HANDLER(NM_DBLCLK, OnDoubleClick)
    END_MSG_MAP()

    // Handler prototypes:
    //  LRESULT MessageHandler(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
    //  LRESULT CommandHandler(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled);
    //  LRESULT NotifyHandler(int idCtrl, LPNMHDR pnmh, BOOL& bHandled);
    LRESULT OnLvnBeginDrag(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/);
    LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
    LRESULT OnItemChanged(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/);
    LRESULT OnDoubleClick(int idCtrl, LPNMHDR pnmh, BOOL& bHandled);
    LRESULT OnMyDpiChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
    using ItemCountChangedCallback = std::function<void(CThumbsView*, bool)>;

    void SetOnItemCountChanged(ItemCountChangedCallback&& callback);
    LRESULT OnMButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    int maxwidth, maxheight;
    void Init(FileList& model, bool extended = false);
    int AddImage(LPCTSTR FileName, LPCTSTR Title, bool ensureVisible = false, Gdiplus::Image* Img = NULL);
    bool MyDeleteItem(int ItemIndex);
    int DeleteSelected();
    void MyDeleteAllItems();
    LPCTSTR GetFileName(int ItemIndex);
    LRESULT OnKeyDown(TCHAR vk, UINT cRepeat, UINT flags);
    CImageViewWindow ImageView;
    DWORD Run();
    bool ViewSelectedImage();
    bool ExtendedView;
    void OutDateThumb(int nIndex);
    bool StopBackgroundThread(bool wait = false);
    void SelectLastItem();
    bool CopySelectedItemsToClipboard() const;
    void SetDeletePhysicalFiles(bool doDelete);
    CImageViewItem getNextImgViewItem(const CImageViewItem& currentItem) override;
    CImageViewItem getPrevImgViewItem(const CImageViewItem& currentItem) override;
    void beginAdd();
    void endAdd();

private:
    static constexpr UINT WM_THUMBNAIL_READY = WM_APP + 1;
    static constexpr UINT WM_ADD_IMAGE = WM_APP + 2;

    struct ThumbnailRequest {
        std::weak_ptr<FileListItem> Item;
        CString FileName;
        size_t Revision = 0;
        int Width = 0;
        int Height = 0;
        int FullHeight = 0;
        UINT Dpi = USER_DEFAULT_SCREEN_DPI;
        bool Extended = false;
    };
    struct ThumbnailResult {
        ThumbnailRequest Request;
        std::unique_ptr<Gdiplus::Bitmap> Bitmap;
        int ImageWidth = 0;
        int ImageHeight = 0;
    };
    struct AddImageRequest {
        LPCTSTR FileName;
        LPCTSTR Title;
        bool EnsureVisible;
        Gdiplus::Image* Image;
        int Result = -1;
    };

    LRESULT onGetDispInfo(int idCtrl, LPNMHDR hdr, BOOL& handled);
    LRESULT onCustomDraw(int idCtrl, LPNMHDR hdr, BOOL& handled);
    LRESULT onOwnerDataStateChanged(int idCtrl, LPNMHDR hdr, BOOL& handled);
    LRESULT onThumbnailReady(UINT msg, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT onAddImage(UINT msg, WPARAM wParam, LPARAM lParam, BOOL& handled);
    ThumbnailRequest makeThumbnailRequest(const std::shared_ptr<FileListItem>& item) const;
    ThumbnailResult renderThumbnail(ThumbnailRequest request, Gdiplus::Image* image = nullptr);
    void applyThumbnail(ThumbnailResult result);
    void requestThumbnail(const std::shared_ptr<FileListItem>& item);
    void deleteItems(const std::vector<int>& indices);
    std::vector<int> selectedIndices() const;
    int dragInsertionPosition(POINTL screenPoint, bool scroll);
    void clearDragInsertionMark();
    void revokeReorderDropTarget();
    void updateThumbnailCapacity();
    void moveSelectedItems(const std::vector<int>& indices, int position);
    void NotifyItemCountChanged(bool selected = true);
    void createResources();

    FileList* model_ = nullptr;
    ItemCountChangedCallback callback_;
    bool deletePhysicalFiles_;
    std::deque<ThumbnailRequest> thumbQueue_;
    std::deque<ThumbnailResult> completedThumbnails_;
    std::mutex thumbQueueMutex_;
    std::condition_variable thumbQueueCondition_;
    int thumbnailWidth_ = 0, thumbnailHeight_ = 0;
    int fullThumbHeight_ = 0;
    bool batchAdd_ = false;
    bool changingItems_ = false;
    bool destroying_ = false;
    bool reorderDropTargetRegistered_ = false;
    size_t thumbnailCapacity_ = 256;

    // The image list is destroyed when the list-view control is destroyed.
    CImageList imageList_;
    ThumbnailCache thumbnailCache_ { imageList_ };
};


#endif // THUMBSVIEW_H
