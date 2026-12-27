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

#include "ThumbsView.h"
#include "Core/Utils/StringUtils.h"

#include <algorithm>
#include <strsafe.h>

#include "Core/Images/ImageLoader.h"
#include "Core/Images/Utils.h"
#include "Core/ServiceLocator.h"
#include "Core/Settings/WtlGuiSettings.h"
#include "Core/i18n/Translator.h"
#include "Func/IuCommonFunctions.h"
#include "Func/MyDataObject.h"
#include "Func/MyDropSource.h"
#include "Func/MyUtils.h"
#include "Func/WinUtils.h"
#include "Gui/CommonDefines.h"
#include "Gui/Dialogs/LogWindow.h"
#include "Gui/Dialogs/MainDlg.h"
#include "Gui/GuiTools.h"
#include "Gui/Helpers/DPIHelper.h"
#include "Video/VideoGrabber.h"

namespace {
Gdiplus::TextRenderingHint getSystemTextRenderingHint() {
    BOOL fontSmoothingEnabled = FALSE;
    if (!SystemParametersInfo(SPI_GETFONTSMOOTHING, 0, &fontSmoothingEnabled, 0) || !fontSmoothingEnabled) {
        return Gdiplus::TextRenderingHintSingleBitPerPixelGridFit;
    }

    UINT fontSmoothingType = FE_FONTSMOOTHINGSTANDARD;
    if (SystemParametersInfo(SPI_GETFONTSMOOTHINGTYPE, 0, &fontSmoothingType, 0)
        && fontSmoothingType == FE_FONTSMOOTHINGCLEARTYPE) {
        return Gdiplus::TextRenderingHintClearTypeGridFit;
    }

    return Gdiplus::TextRenderingHintAntiAliasGridFit;
}
}

// CThumbsView
CThumbsView::CThumbsView() : deletePhysicalFiles_(false) {
    maxwidth = 0;
    maxheight = 0;
    ExtendedView = false;
}

CThumbsView::~CThumbsView() {
    StopBackgroundThread(true);
}

void CThumbsView::Init(FileList& model, bool extended) {
    model_ = &model;
    ExtendedView = extended;
    createResources();
    SetItemCount(static_cast<int>(model_->getFileCount()));
    Start(THREAD_PRIORITY_BELOW_NORMAL);
    ImageView.Create(m_hWnd);
    SetExtendedListViewStyle(GetExtendedListViewStyle() | LVS_EX_DOUBLEBUFFER | LVS_EX_BORDERSELECT);
}

int CThumbsView::AddImage(LPCTSTR fileName, LPCTSTR title, bool ensureVisible, Gdiplus::Image* img) {
    if (::GetCurrentThreadId() != ::GetWindowThreadProcessId(m_hWnd, nullptr)) {
        AddImageRequest request { fileName, title, ensureVisible, img };
        SendMessage(WM_ADD_IMAGE, 0, reinterpret_cast<LPARAM>(&request));
        return request.Result;
    }
    if (!fileName || destroying_) {
        return -1;
    }

    int index = static_cast<int>(model_->getFileCount());
    model_->add(fileName, title);
    auto item = model_->getItem(index);
    item->ThumbnailRequested = img != nullptr;
    ListView_SetItemCountEx(m_hWnd, index + 1, LVSICF_NOSCROLL);
    if (img) {
        applyThumbnail(renderThumbnail(makeThumbnailRequest(item), img));
    }
    if (!batchAdd_) {
        if (ensureVisible) {
            EnsureVisible(index, FALSE);
        }
        RedrawItems(index, index);
        NotifyItemCountChanged();
    }
    return index;
}

LRESULT CThumbsView::onAddImage(UINT, WPARAM, LPARAM lParam, BOOL&) {
    auto* request = reinterpret_cast<AddImageRequest*>(lParam);
    request->Result = AddImage(request->FileName, request->Title, request->EnsureVisible, request->Image);
    return 0;
}

bool CThumbsView::MyDeleteItem(int index) {
    if (index < 0 || index >= GetItemCount()) {
        return false;
    }
    deleteItems({ index });
    return true;
}

LRESULT CThumbsView::OnMButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
    POINT p = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

    int ItemIndex = HitTest(p, nullptr); // Getting the index of item was clicked (by middle button)
    if (ItemIndex < 0)
        return 0;

    if (GetItemState(ItemIndex, LVIS_SELECTED) != LVIS_SELECTED) {
        MyDeleteItem(ItemIndex);
    } else if (GetNextItem(-1, LVNI_SELECTED) >= 0) {
        DeleteSelected();
    }

    bHandled = true;
    return 0;
}

std::vector<int> CThumbsView::selectedIndices() const {
    std::vector<int> indices;
    for (int index = GetNextItem(-1, LVNI_SELECTED); index >= 0; index = GetNextItem(index, LVNI_SELECTED)) {
        indices.push_back(index);
    }
    return indices;
}

int CThumbsView::DeleteSelected() {
    auto indices = selectedIndices();
    if (!indices.empty()) {
        deleteItems(indices);
    }
    return static_cast<int>(indices.size());
}

void CThumbsView::deleteItems(const std::vector<int>& indices) {
    auto selected = selectedIndices();
    const int focused = GetNextItem(-1, LVNI_FOCUSED);
    changingItems_ = true;
    SetRedraw(FALSE);
    SetItemState(-1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    for (int index : indices) {
        auto item = model_->getItem(index);
        thumbnailCache_.remove(item.get());
        if (deletePhysicalFiles_ && !item->FileName.IsEmpty()) {
            DeleteFile(item->FileName);
        }
    }
    model_->removeItems(indices);
    SetItemCount(static_cast<int>(model_->getFileCount()));
    auto restoreState = [&](int index, UINT state) {
        if (index < 0) {
            return;
        }
        auto it = std::lower_bound(indices.begin(), indices.end(), index);
        if (it == indices.end() || *it != index) {
            SetItemState(index - static_cast<int>(it - indices.begin()), state, state);
        }
    };
    for (int index : selected) {
        restoreState(index, LVIS_SELECTED);
    }
    restoreState(focused, LVIS_FOCUSED);
    if (focused >= 0 && std::binary_search(indices.begin(), indices.end(), focused) && GetItemCount()) {
        const int preceding
            = static_cast<int>(std::lower_bound(indices.begin(), indices.end(), focused) - indices.begin());
        SetItemState(std::min(focused - preceding, GetItemCount() - 1), LVIS_FOCUSED, LVIS_FOCUSED);
    }
    SetRedraw(TRUE);
    changingItems_ = false;
    Invalidate();
    NotifyItemCountChanged();
}

void CThumbsView::MyDeleteAllItems() {
    changingItems_ = true;
    SetItemState(-1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    thumbnailCache_.clear();
    model_->clear();
    {
        std::lock_guard lock(thumbQueueMutex_);
        thumbQueue_.clear();
        completedThumbnails_.clear();
    }
    SetItemCount(0);
    imageList_.SetImageCount(1);
    changingItems_ = false;
    NotifyItemCountChanged();
}

LPCTSTR CThumbsView::GetFileName(int index) {
    auto item = model_ ? model_->getItem(index) : nullptr;
    return item ? item->FileName.GetString() : nullptr;
}

LRESULT CThumbsView::OnKeyDown(TCHAR vk, UINT cRepeat, UINT flags) {
    if (vk == VK_DELETE)
        DeleteSelected();
    else if (vk == _T('A')) {
        if (GetKeyState(VK_CONTROL)) // Check if Ctrl key is hold
        {
            SetItemState(-1, LVIS_SELECTED, LVIS_SELECTED);
        }
    } else if (vk == _T('C') && GetKeyState(VK_CONTROL)) {
        CopySelectedItemsToClipboard();
    } else {
        SetMsgHandled(FALSE);
    }
    return 0;
}

CThumbsView::ThumbnailRequest CThumbsView::makeThumbnailRequest(const std::shared_ptr<FileListItem>& item) const {
    return { item,
             item ? item->FileName : CString(),
             item ? item->ThumbnailRevision : 0,
             thumbnailWidth_,
             thumbnailHeight_,
             fullThumbHeight_,
             DPIHelper::GetDpiForDialog(m_hWnd),
             ExtendedView };
}

CThumbsView::ThumbnailResult CThumbsView::renderThumbnail(ThumbnailRequest request, Gdiplus::Image* img) {
    using namespace Gdiplus;
    auto* settings = ServiceLocator::instance()->settings<WtlGuiSettings>();
    std::unique_ptr<Image> bm;
    const CString& filename = request.FileName;
    const bool hasFile = !filename.IsEmpty();
    UINT dpi = request.Dpi;
    float dpiScale = dpi / 96.0f;
    const int width = request.Width;
    const int height = request.Height;
    int imgwidth = 0, imgheight = 0, newwidth = 0, newheight = 0;
    std::shared_ptr<GdiPlusImage> grabbedFrame;
    bool isImage = img || ImageLoader::IsImage(filename);
    bool isVideo = settings->ShowPreviewForVideoFiles && IsVideoFile(filename);
    std::optional<AbstractFrameGrabber::StreamInfo> videoInfo;

    if (isVideo && CommonGuiSettings::IsFFmpegAvailable()) {
        VideoGrabber grabber(false, false);
        grabber.setVideoEngine(VideoGrabber::veAvcodec);
        grabber.setFrameCount(1);
        grabber.setOnFrameGrabbed([&](const std::string&, int64_t, const std::shared_ptr<AbstractImage>& frame) {
            grabbedFrame = std::dynamic_pointer_cast<GdiPlusImage>(frame);
            if (!grabbedFrame) {
                LOG(WARNING) << "Frame is not an instance of GdiPlusImage";
                return;
            }
            img = grabbedFrame->getBitmap();
        });

        try {
            grabber.grab(W2U(filename));
        }
        catch (const std::exception& ex) {
            LOG(WARNING) << ex.what();
        }
        videoInfo = grabber.getInfo();
    }

    CString srcImageFormat;

    if (isImage || (isVideo && img)) {
        if (img) {
            imgwidth = img->GetWidth();
            imgheight = img->GetHeight();
            bm = ImageUtils::GetThumbnail(img, request.Width, request.Height, 0);
            if (bm) {
                newwidth = bm->GetWidth();
                newheight = bm->GetHeight();
            }
        }

        else if (isImage && hasFile) {
            Gdiplus::Size originalImageSize;
            bm = ImageUtils::GetThumbnail(filename, request.Width, request.Height, &originalImageSize, &srcImageFormat);
            if (bm) {
                imgwidth = originalImageSize.Width;
                imgheight = originalImageSize.Height;
                newwidth = bm->GetWidth();
                newheight = bm->GetHeight();
            }
        }
    }
    auto bitmap = std::make_unique<Bitmap>(width, request.FullHeight);
    Graphics gr(bitmap.get());

    gr.SetPageUnit(UnitPixel);
    gr.SetTextRenderingHint(getSystemTextRenderingHint());

    gr.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    gr.Clear(Color(255, 255, 255, 255));

    RectF bounds(1, 1, float(width), float(height));

    if ((isImage && hasFile) && !bm) {
        LinearGradientBrush brush(bounds, Color(130, 255, 0, 0), Color(255, 0, 0, 0),
                                  LinearGradientModeBackwardDiagonal);

        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        Font font(L"Arial", 15 * dpiScale, FontStyleBold, Gdiplus::UnitPixel);
        ServiceLocator::instance()->logger()->write(
            ILogger::logWarning, TR("List of Images"), TR("Cannot load the thumbnail for this image."),
            str(IuStringUtils::FormatWide(TR("File: %1%")) % filename.GetString()).c_str());
        gr.DrawString(TR("Unable to load picture"), -1, &font, bounds, &format, &brush);
    }

    else {
        LinearGradientBrush br(bounds, Color(255, 255, 255, 255), Color(255, 210, 210, 210),
                               LinearGradientModeBackwardDiagonal);

        if (ImageLoader::IsImage(filename))
            gr.FillRectangle(&br, 1, 1, width - 1, height - 1);
        gr.SetInterpolationMode(InterpolationModeHighQualityBicubic);

        if (hasFile && !img && !ImageLoader::IsImage(filename)) {
            int size = MulDiv(64, dpi, USER_DEFAULT_SCREEN_DPI);

            CBitmap associatedIcon = GuiTools::GetAssociatedIconAsBitmap(filename, nullptr, size);
            if (associatedIcon) {
                std::unique_ptr<Bitmap> bitmap(ImageUtils::GetBitmapFromHBitmap(associatedIcon));
                if (bitmap) {
                    gr.DrawImage(bitmap.get(), (width - size) / 2 + 1, (height - size) / 2, size, size);
                }
            }
        }

        if (bm) {
            gr.DrawImage(bm.get(), (int)((width - newwidth) / 2) + 1, (int)((height - newheight) / 2), (int)newwidth,
                         (int)newheight);
        }


        RectF bounds(0, float(height), float(width), float(request.FullHeight - request.Height));

        if (request.Extended) {
            LinearGradientBrush br2(bounds, Color(240, 255, 255, 255), Color(200, 210, 210, 210),
                                    LinearGradientModeBackwardDiagonal);
            gr.FillRectangle(&br2, (float)1, (float)height + 1, (float)width - 2, (float)height + 20 - 1);


            if (hasFile) {
                SolidBrush brush(Color(255, 0, 0, 0));
                StringFormat format;
                format.SetAlignment(StringAlignmentCenter);
                format.SetLineAlignment(StringAlignmentCenter);
                Font font(L"Tahoma", 10 * dpiScale, FontStyleRegular, Gdiplus::UnitPixel);
                CString Buffer;
                std::string fileSizeStr
                    = IuCoreUtils::FileSizeToString(IuCoreUtils::GetFileSize(WCstringToUtf8(filename)));
                CString buf2 = Utf8ToWCstring(fileSizeStr);

                if (ImageLoader::IsImage(filename) && bm) {
                    Buffer.Format(_T("%s %dx%d (%s)"), srcImageFormat.MakeUpper().GetString(), imgwidth, imgheight,
                                  buf2.GetString());
                } else if (isVideo) {
                    if (videoInfo) {
                        CString codecName { U2WC(videoInfo->codecName) };
                        codecName.MakeUpper();
                        Buffer.Format(_T("%s (%s)"), codecName.GetString(),
                                      /* videoInfo->width, videoInfo->height, */ buf2.GetString());
                    } else {
                        Buffer.Format(TR("VIDEO %s"), buf2.GetString());
                    }
                } else {
                    Buffer = buf2;
                }
                gr.DrawString(Buffer, -1, &font, bounds, &format, &brush);
            }
        }
    }

    return { std::move(request), std::move(bitmap), imgwidth, imgheight };
}

void CThumbsView::applyThumbnail(ThumbnailResult result) {
    auto item = result.Request.Item.lock();
    if (!item || item->ThumbnailRevision != result.Request.Revision) {
        return;
    }
    int index = model_->indexOf(item.get());
    if (index < 0) {
        return;
    }
    item->ThumbnailRequested = false;
    if (!result.Bitmap) {
        return;
    }
    maxwidth = std::max(maxwidth, result.ImageWidth);
    maxheight = std::max(maxheight, result.ImageHeight);
    HBITMAP handle = nullptr;
    result.Bitmap->GetHBITMAP(Gdiplus::Color(255, 255, 255), &handle);
    CBitmap bitmap(handle);
    if (!bitmap) {
        return;
    }
    updateThumbnailCapacity();
    const auto* evicted = thumbnailCache_.put(item.get(), bitmap, thumbnailCapacity_);
    if (evicted) {
        int evictedIndex = model_->indexOf(evicted);
        if (evictedIndex >= 0) {
            RedrawItems(evictedIndex, evictedIndex);
        }
    }
    RedrawItems(index, index);
}

void CThumbsView::updateThumbnailCapacity() {
    // Keep room for all visible thumbnails, even on large displays.
    CRect clientRect;
    GetClientRect(clientRect);
    size_t visibleCapacity
        = static_cast<size_t>(clientRect.Width() / thumbnailWidth_ + 2) * (clientRect.Height() / fullThumbHeight_ + 2);
    thumbnailCapacity_ = std::max(thumbnailCapacity_, visibleCapacity);
}

DWORD CThumbsView::Run() {
    HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    while (true) {
        ThumbnailRequest request;
        {
            std::unique_lock lock(thumbQueueMutex_);
            thumbQueueCondition_.wait(lock, [&] { return ShouldStop() || !thumbQueue_.empty(); });
            if (ShouldStop()) {
                break;
            }
            request = std::move(thumbQueue_.front());
            thumbQueue_.pop_front();
        }
        if (request.Item.expired()) {
            continue;
        }
        ThumbnailResult result;
        try {
            result = renderThumbnail(request);
        }
        catch (const std::exception& ex) {
            LOG(WARNING) << "Could not load thumbnail: " << ex.what();
            result.Request = std::move(request);
        }
        {
            std::lock_guard lock(thumbQueueMutex_);
            completedThumbnails_.push_back(std::move(result));
        }
        PostMessage(WM_THUMBNAIL_READY);
    }
    if (SUCCEEDED(comResult)) {
        CoUninitialize();
    }
    return 0;
}

LRESULT CThumbsView::onThumbnailReady(UINT, WPARAM, LPARAM, BOOL&) {
    std::deque<ThumbnailResult> results;
    {
        std::lock_guard lock(thumbQueueMutex_);
        results.swap(completedThumbnails_);
    }
    if (!destroying_) {
        for (auto& result : results) {
            applyThumbnail(std::move(result));
        }
    }
    return 0;
}

bool CThumbsView::ViewSelectedImage() {
    int nCurItem;
    if ((nCurItem = GetNextItem(-1, LVNI_ALL | LVNI_SELECTED)) < 0) {
        return false;
    }

    LPCTSTR FileName = GetFileName(nCurItem);

    if (!FileName) {
        return false;
    }

    if (ImageLoader::IsImage(FileName)) {
        CImageViewItem imgViewItem;
        imgViewItem.index = nCurItem;
        imgViewItem.fileName = FileName;
        HWND wizardDlg = ::GetParent(GetParent());
        ImageView.ViewImage(imgViewItem, wizardDlg);
        ImageView.setCallback(this);
        return true;
    }
    return false;
}

namespace {
class ATL_NO_VTABLE ReorderDropTarget : public CComObjectRootEx<CComSingleThreadModel>, public IDropTarget {
public:
    BEGIN_COM_MAP(ReorderDropTarget)
    COM_INTERFACE_ENTRY(IDropTarget)
    END_COM_MAP()

    void initialize(std::function<int(POINTL, bool)> getPosition, std::function<void()> clearMark) {
        getPosition_ = std::move(getPosition);
        clearMark_ = std::move(clearMark);
    }

    STDMETHODIMP DragEnter(IDataObject*, DWORD keyState, POINTL point, DWORD* effect) override {
        return DragOver(keyState, point, effect);
    }

    STDMETHODIMP DragOver(DWORD, POINTL point, DWORD* effect) override {
        updatePosition(point, effect, true);
        return S_OK;
    }

    STDMETHODIMP DragLeave() override {
        overTarget_ = false;
        clearMark_();
        return S_OK;
    }

    STDMETHODIMP Drop(IDataObject*, DWORD, POINTL point, DWORD* effect) override {
        position_ = updatePosition(point, effect, false);
        DragLeave();
        return S_OK;
    }

    bool isOverTarget() const {
        return overTarget_;
    }

    int position() const {
        return position_;
    }

private:
    int updatePosition(POINTL point, DWORD* effect, bool scroll) {
        int position = (*effect & DROPEFFECT_COPY) ? getPosition_(point, scroll) : -1;
        overTarget_ = position >= 0;
        // Keep external OLE drops copy-only. The internal drop changes the model order.
        *effect = overTarget_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        if (!overTarget_) {
            clearMark_();
        }
        return position;
    }

    std::function<int(POINTL, bool)> getPosition_;
    std::function<void()> clearMark_;
    bool overTarget_ = false;
    int position_ = -1;
};

class ReorderDropSource : public CMyDropSource {
public:
    explicit ReorderDropSource(ReorderDropTarget* target) : target_(target) {
    }

    HRESULT __stdcall GiveFeedback(DWORD effect) override {
        if ((effect & DROPEFFECT_COPY) && target_ && target_->isOverTarget()) {
            HCURSOR cursor = LoadCursor(nullptr, IDC_SIZEALL);
            if (cursor) {
                SetCursor(cursor);
                return S_OK;
            }
        }
        return CMyDropSource::GiveFeedback(effect);
    }

private:
    CComPtr<ReorderDropTarget> target_;
};
}

int CThumbsView::dragInsertionPosition(POINTL screenPoint, bool scroll) {
    if (destroying_) {
        return -1;
    }
    POINT point { screenPoint.x, screenPoint.y };
    ScreenToClient(&point);
    CRect clientRect;
    GetClientRect(clientRect);
    if (!clientRect.PtInRect(point)) {
        clearDragInsertionMark();
        return -1;
    }

    const int edge = MulDiv(24, DPIHelper::GetDpiForDialog(m_hWnd), USER_DEFAULT_SCREEN_DPI);
    if (scroll && point.y < edge) {
        ListView_Scroll(m_hWnd, 0, -edge);
    } else if (scroll && point.y >= clientRect.bottom - edge) {
        ListView_Scroll(m_hWnd, 0, edge);
    }
    LVINSERTMARK mark { sizeof(mark) };
    mark.iItem = -1;
    int position;
    if (ListView_InsertMarkHitTest(m_hWnd, &point, &mark) && mark.iItem >= 0) {
        position = mark.iItem + ((mark.dwFlags & LVIM_AFTER) != 0);
    } else {
        mark.iItem = HitTest(point, nullptr);
        if (mark.iItem >= 0) {
            CRect itemRect;
            GetItemRect(mark.iItem, &itemRect, LVIR_BOUNDS);
            bool after = point.x >= itemRect.CenterPoint().x;
            if (GetExStyle() & WS_EX_LAYOUTRTL) {
                after = !after;
            }
            mark.dwFlags = after ? LVIM_AFTER : 0;
            position = mark.iItem + (after ? 1 : 0);
        } else {
            position = GetItemCount();
            mark.iItem = position - 1;
            mark.dwFlags = LVIM_AFTER;
        }
    }
    ListView_SetInsertMark(m_hWnd, &mark);
    return position;
}

void CThumbsView::clearDragInsertionMark() {
    if (!destroying_) {
        LVINSERTMARK mark { sizeof(mark) };
        mark.iItem = -1;
        ListView_SetInsertMark(m_hWnd, &mark);
    }
}

void CThumbsView::revokeReorderDropTarget() {
    if (reorderDropTargetRegistered_) {
        reorderDropTargetRegistered_ = false;
        ::RevokeDragDrop(m_hWnd);
    }
}

void CThumbsView::moveSelectedItems(const std::vector<int>& indices, int position) {
    if (indices.empty() || position < 0 || position > GetItemCount()) {
        return;
    }
    auto focused = model_->getItem(GetNextItem(-1, LVNI_FOCUSED));
    changingItems_ = true;
    SetRedraw(FALSE);
    SetItemState(-1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    int first = static_cast<int>(model_->moveItems(indices, position));
    for (int i = first; i < first + static_cast<int>(indices.size()); ++i) {
        SetItemState(i, LVIS_SELECTED, LVIS_SELECTED);
    }
    int focusedIndex = model_->indexOf(focused.get());
    SetItemState(focusedIndex >= 0 ? focusedIndex : first, LVIS_FOCUSED, LVIS_FOCUSED);
    SetRedraw(TRUE);
    changingItems_ = false;
    Invalidate();
    NotifyItemCountChanged();
}

LRESULT CThumbsView::OnLvnBeginDrag(int, LPNMHDR, BOOL&) {
    auto indices = selectedIndices();
    if (indices.empty() || destroying_ || reorderDropTargetRegistered_) {
        return 0;
    }
    CComPtr<CMyDataObject> dataObject;
    dataObject.Attach(new CMyDataObject());
    std::vector<std::shared_ptr<FileListItem>> draggedItems;
    for (int index : indices) {
        auto item = model_->getItem(index);
        dataObject->AddFile(item->FileName);
        draggedItems.push_back(std::move(item));
    }

    CComObject<ReorderDropTarget>* targetObject = nullptr;
    CComPtr<ReorderDropTarget> dropTarget;
    if (SUCCEEDED(CComObject<ReorderDropTarget>::CreateInstance(&targetObject))) {
        dropTarget = targetObject;
        dropTarget->initialize([this](POINTL point, bool scroll) { return dragInsertionPosition(point, scroll); },
                               [this] { clearDragInsertionMark(); });
    }
    CComPtr<CMyDropSource> dropSource;
    dropSource.Attach(new ReorderDropSource(dropTarget));
    if (dropTarget) {
        // Register only for our own drag, so other applications can still drop files on the wizard.
        reorderDropTargetRegistered_ = SUCCEEDED(::RegisterDragDrop(m_hWnd, dropTarget));
    }

    // Prevent the wizard from importing its own files during an internal drag.
    HWND wizard = ::GetParent(GetParent());
    ::SendMessage(wizard, MYWM_ENABLEDROPTARGET, 0, 0);
    DWORD effect = 0;
    HRESULT result = ::DoDragDrop(dataObject, dropSource, DROPEFFECT_COPY, &effect);
    revokeReorderDropTarget();
    int position = result == DRAGDROP_S_DROP && dropTarget ? dropTarget->position() : -1;
    ::SendMessage(wizard, MYWM_ENABLEDROPTARGET, 1, 0);
    if (destroying_) {
        return 0;
    }
    clearDragInsertionMark();
    if (position >= 0) {
        // OLE runs a nested message loop, so resolve the original files again.
        indices.clear();
        for (const auto& item : draggedItems) {
            int index = model_->indexOf(item.get());
            if (index >= 0) {
                indices.push_back(index);
            }
        }
        std::sort(indices.begin(), indices.end());
        moveSelectedItems(indices, position);
    }
    return 0;
}

LRESULT CThumbsView::OnDestroy(UINT, WPARAM, LPARAM, BOOL& handled) {
    destroying_ = true;
    revokeReorderDropTarget();
    StopBackgroundThread(true);
    thumbnailCache_.clear();
    if (ImageView) {
        ImageView.DestroyWindow();
    }
    handled = FALSE;
    return 0;
}

void CThumbsView::OutDateThumb(int index) {
    auto item = model_ ? model_->getItem(index) : nullptr;
    if (!item) {
        return;
    }
    ++item->ThumbnailRevision;
    item->ThumbnailRequested = false;
    thumbnailCache_.remove(item.get());
    requestThumbnail(item);
    RedrawItems(index, index);
}

bool CThumbsView::StopBackgroundThread(bool wait) {
    if (!IsRunning()) {
        return false;
    }
    {
        std::lock_guard lock(thumbQueueMutex_);
        thumbQueue_.clear();
        SignalStop();
    }
    thumbQueueCondition_.notify_one();
    if (wait) {
        WinUtils::MsgWaitForSingleObject(m_hThread, INFINITE);
        Release();
        std::lock_guard lock(thumbQueueMutex_);
        completedThumbnails_.clear();
    }
    return true;
}

void CThumbsView::SelectLastItem() {
    int last = GetItemCount() - 1;
    if (last >= 0) {
        SetItemState(-1, 0, LVIS_SELECTED);
        SetItemState(last, LVIS_SELECTED, LVIS_SELECTED);
        EnsureVisible(last, FALSE);
    }
}

void CThumbsView::SetDeletePhysicalFiles(bool doDelete) {
    deletePhysicalFiles_ = doDelete;
}

CImageViewItem CThumbsView::getNextImgViewItem(const CImageViewItem& currentItem) {
    CImageViewItem result;
    result.index = -1;

    int index;
    for (index = currentItem.index + 1; index < GetItemCount(); index++) {
        LPCTSTR FileName = GetFileName(index);
        if (FileName && ImageLoader::IsImage(FileName)) {
            result.index = index;
            result.fileName = FileName;
            return result;
        }
    }

    for (index = 0; index <= currentItem.index && index < GetItemCount(); index++) {
        LPCTSTR FileName = GetFileName(index);
        if (FileName && ImageLoader::IsImage(FileName)) {
            result.index = index;
            result.fileName = FileName;
            return result;
        }
    }
    return result;
}

CImageViewItem CThumbsView::getPrevImgViewItem(const CImageViewItem& currentItem) {
    CImageViewItem result;
    result.index = -1;

    int index;
    for (index = currentItem.index - 1; index >= 0; index--) {
        LPCTSTR FileName = GetFileName(index);
        if (FileName && ImageLoader::IsImage(FileName)) {
            result.index = index;
            result.fileName = FileName;
            return result;
        }
    }

    for (index = GetItemCount() - 1; index >= currentItem.index && index >= 0; index--) {
        LPCTSTR FileName = GetFileName(index);
        if (FileName && ImageLoader::IsImage(FileName)) {
            result.index = index;
            result.fileName = FileName;
            return result;
        }
    }

    return result;
}

void CThumbsView::NotifyItemCountChanged(bool selected) {
    if (callback_) {
        callback_(this, selected);
    }
}

void CThumbsView::createResources() {
    SetRedraw(FALSE);
    constexpr int THUMBNAIL_WIDTH = 150;
    constexpr int THUMBNAIL_HEIGHT = 120;
    const int dpi = DPIHelper::GetDpiForDialog(m_hWnd);
    auto scale = [&](int n) { return MulDiv(n, dpi, USER_DEFAULT_SCREEN_DPI); };
    thumbnailWidth_ = scale(THUMBNAIL_WIDTH);
    thumbnailHeight_ = scale(THUMBNAIL_HEIGHT);
    fullThumbHeight_ = thumbnailHeight_ + (ExtendedView ? scale(20) : 0);
    thumbnailCache_.clear();
    {
        std::lock_guard lock(thumbQueueMutex_);
        thumbQueue_.clear();
        completedThumbnails_.clear();
    }
    for (size_t i = 0; i < model_->getFileCount(); ++i) {
        auto item = model_->getItem(i);
        ++item->ThumbnailRevision;
        item->ThumbnailRequested = false;
    }

    if (imageList_) {
        SetImageList(nullptr, LVSIL_NORMAL);
        imageList_.Destroy();
    }
    const DWORD rtlStyle = ServiceLocator::instance()->translator()->isRTL() ? ILC_MIRROR | ILC_PERITEMMIRROR : 0;
    imageList_.Create(thumbnailWidth_, fullThumbHeight_, ILC_COLOR24 | rtlStyle, 0, 3);

    auto result = renderThumbnail(makeThumbnailRequest(nullptr));
    HBITMAP handle = nullptr;
    result.Bitmap->GetHBITMAP(Gdiplus::Color(255, 255, 255), &handle);
    CBitmap bitmap(handle);
    imageList_.Add(bitmap, static_cast<COLORREF>(0));
    SetImageList(imageList_, LVSIL_NORMAL);
    SetIconSpacing(thumbnailWidth_ + scale(5), fullThumbHeight_ + scale(25));
    SetRedraw(TRUE);
    Invalidate();
}

bool CThumbsView::CopySelectedItemsToClipboard() const {
    return ::SendMessage(GetParent(), WM_COMMAND, MAKELPARAM(CMainDlg::MENUITEM_COPYFILETOCLIPBOARD, 0), 0) != FALSE;
}

LRESULT CThumbsView::OnItemChanged(int, LPNMHDR hdr, BOOL&) {
    NMLISTVIEW* lpStateChange = reinterpret_cast<NMLISTVIEW*>(hdr);
    if (!changingItems_ && ((lpStateChange->uNewState ^ lpStateChange->uOldState) & LVIS_SELECTED)) {
        NotifyItemCountChanged((lpStateChange->uNewState & LVIS_SELECTED) == LVIS_SELECTED);
    }
    return 0;
}

void CThumbsView::SetOnItemCountChanged(ItemCountChangedCallback&& callback) {
    callback_ = std::move(callback);
}

LRESULT CThumbsView::onOwnerDataStateChanged(int, LPNMHDR hdr, BOOL&) {
    auto* state = reinterpret_cast<NMLVODSTATECHANGE*>(hdr);
    if (!changingItems_ && ((state->uNewState ^ state->uOldState) & LVIS_SELECTED)) {
        NotifyItemCountChanged((state->uNewState & LVIS_SELECTED) != 0);
    }
    return 0;
}

LRESULT CThumbsView::onGetDispInfo(int, LPNMHDR hdr, BOOL&) {
    auto& info = reinterpret_cast<NMLVDISPINFO*>(hdr)->item;
    auto item = model_ ? model_->getItem(info.iItem) : nullptr;
    if (info.mask & LVIF_TEXT) {
        StringCchCopy(info.pszText, info.cchTextMax, item ? item->VirtualFileName.GetString() : _T(""));
    }
    if (info.mask & LVIF_IMAGE) {
        info.iImage = item ? thumbnailCache_.get(item.get()) : 0;
    }
    return 0;
}

LRESULT CThumbsView::onCustomDraw(int, LPNMHDR hdr, BOOL&) {
    auto* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(hdr);
    if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) {
        return CDRF_NOTIFYITEMDRAW;
    }
    if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT && model_) {
        auto item = model_->getItem(draw->nmcd.dwItemSpec);
        if (item && thumbnailCache_.get(item.get()) == 0) {
            requestThumbnail(item);
        }
    }
    return CDRF_DODEFAULT;
}

LRESULT CThumbsView::OnDoubleClick(int idCtrl, LPNMHDR pnmh, BOOL& bHandled) {
    auto itemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pnmh);

    LPCTSTR FileName = GetFileName(itemActivate->iItem);
    if (!FileName) {
        return 0;
    }
    if (ImageLoader::IsImage(FileName)) {
        ViewSelectedImage();
    } else if (IsVideoFile(FileName)) {
        ::SendMessage(GetParent(), WM_COMMAND, MAKELPARAM(CMainDlg::MENUITEM_OPENINDEFAULTVIEWER, 0), 0);
    }
    return 0;
}

LRESULT CThumbsView::OnMyDpiChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    if (!destroying_ && model_) {
        createResources();
    }
    return 0;
}

void CThumbsView::requestThumbnail(const std::shared_ptr<FileListItem>& item) {
    if (item->ThumbnailRequested || destroying_ || !thumbnailWidth_) {
        return;
    }
    updateThumbnailCapacity();
    item->ThumbnailRequested = true;
    auto request = makeThumbnailRequest(item);
    {
        std::lock_guard lock(thumbQueueMutex_);
        if (thumbQueue_.size() >= thumbnailCapacity_) {
            auto& discarded = thumbQueue_.back();
            auto discardedItem = discarded.Item.lock();
            if (discardedItem && discardedItem->ThumbnailRevision == discarded.Revision) {
                discardedItem->ThumbnailRequested = false;
            }
            thumbQueue_.pop_back();
        }
        thumbQueue_.push_front(std::move(request));
    }
    thumbQueueCondition_.notify_one();
}

void CThumbsView::beginAdd() {
    batchAdd_ = true;
    SetRedraw(FALSE);
}

void CThumbsView::endAdd() {
    batchAdd_ = false;
    SetRedraw(TRUE);
    InvalidateRect(nullptr);
    NotifyItemCountChanged();
}
