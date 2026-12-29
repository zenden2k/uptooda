// ImageEditorView.cpp : implementation of the CImageEditorView class
//
/////////////////////////////////////////////////////////////////////////////

#include "ImageEditorView.h"
#include "MagnifierWindow.h"

#include "3rdpart/GdiPlusH.h"
#include "Gui/GuiTools.h"
#include "Gui/Helpers/DPIHelper.h"
#include "../MovableElements.h"
#include "../InputBox.h"
#include "resource.h"

namespace ImageEditor {

BOOL CImageEditorView::PreTranslateMessage(MSG* msg) {
    if (!canvas_) {
        return FALSE;
    }

    if (msg->wParam == VK_CONTROL && canvas_->getCursor() == CursorType::ZOOM_IN
        && (msg->message == WM_KEYDOWN || msg->message == WM_KEYUP || msg->message == WM_SYSKEYDOWN
            || msg->message == WM_SYSKEYUP)) {
        updateCanvasCursor();
    }

    if (msg->message == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(msg->wParam) & MK_CONTROL)) {
        const POINT screenPoint = { GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
        if (msg->hwnd == m_hWnd || WindowFromPoint(screenPoint) == m_hWnd) {
            BOOL handled = TRUE;
            OnMouseWheel(msg->message, msg->wParam, msg->lParam, handled);
            return handled;
        }
    }

    if (msg->message != WM_KEYDOWN || !(GetKeyState(VK_CONTROL) & 0x8000) || (GetKeyState(VK_MENU) & 0x8000)) {
        return FALSE;
    }
    int steps;
    switch (msg->wParam) {
    case VK_OEM_PLUS:
    case VK_ADD:
        steps = 1;
        break;
    case VK_OEM_MINUS:
    case VK_SUBTRACT:
        steps = -1;
        break;
    default:
        return FALSE;
    }

    RECT clientRect;
    GetClientRect(&clientRect);
    POINT scrollOffset;
    GetScrollOffset(scrollOffset);
    const SIZE size = canvas_->getZoomedSize();
    const POINT anchor = { std::min(clientRect.right, size.cx - scrollOffset.x) / 2,
                           std::min(clientRect.bottom, size.cy - scrollOffset.y) / 2 };
    canvas_->zoomBySteps(steps, anchor, scrollOffset);
    return TRUE;
}

LRESULT CImageEditorView::OnPaint(UINT, WPARAM, LPARAM, BOOL&) {
    CPaintDC dc(m_hWnd);
    const RECT& paintRect = dc.m_ps.rcPaint;
    if (IsRectEmpty(&paintRect)) {
        return 0;
    }

    RECT clientRect;
    GetClientRect(&clientRect);
    paintFrame(dc, paintRect, { clientRect.right, clientRect.bottom });
    POINT cursor;
    if (GetCursorPos(&cursor) && (WindowFromPoint(cursor) == m_hWnd || GetCapture() == m_hWnd)) {
        ScreenToClient(&cursor);
        updateMagnifier(cursor);
    }
    return 0;
}

bool CImageEditorView::ensurePaintBuffer(HDC dc, SIZE size) {
    if (paintBufferSize_.cx == size.cx && paintBufferSize_.cy == size.cy) {
        return true;
    }
    if (!paintBufferDc_.m_hDC && !paintBufferDc_.CreateCompatibleDC(dc)) {
        return false;
    }

    const HBITMAP bitmap = ::CreateCompatibleBitmap(dc, size.cx, size.cy);
    if (!bitmap) {
        return false;
    }
    if (!paintBuffer_.IsNull()) {
        paintBuffer_.DeleteObject();
    }
    paintBuffer_.Attach(bitmap);
    paintBufferSize_ = size;
    return true;
}

void CImageEditorView::paintFrame(HDC dc, const RECT& paintRect, SIZE clientSize) {
    if (!canvas_ || !canvas_->currentDocument()) {
        ::FillRect(dc, &paintRect, backgroundBrush_);
        return;
    }

    POINT scrollOffset;
    GetScrollOffset(scrollOffset);
    const HBITMAP oldBitmap = ensurePaintBuffer(dc, clientSize) ? paintBufferDc_.SelectBitmap(paintBuffer_) : nullptr;
    HDC target = dc;
    if (oldBitmap) {
        target = paintBufferDc_;
        paintBufferDc_.IntersectClipRect(&paintRect);
    }

    ::FillRect(target, &paintRect, backgroundBrush_);
    canvas_->render(target, paintRect, scrollOffset);

    if (oldBitmap) {
        paintBufferDc_.SelectClipRgn(nullptr);
        ::BitBlt(dc, paintRect.left, paintRect.top, paintRect.right - paintRect.left, paintRect.bottom - paintRect.top,
                 paintBufferDc_, paintRect.left, paintRect.top, SRCCOPY);
        paintBufferDc_.SelectBitmap(oldBitmap);
    }
}

LRESULT CImageEditorView::OnTimer(UINT, WPARAM wParam, LPARAM, BOOL&) {
    if (wParam != ID_AUTOSCROLL_TIMER) {
        return 0;
    }
    if (!canvas_ || !canvas_->isDrawing()) {
        KillTimer(ID_AUTOSCROLL_TIMER);
        isAutoScrollActive_ = false;
        return 0;
    }

    POINT clientPoint;
    GetCursorPos(&clientPoint);
    ScreenToClient(&clientPoint);

    RECT clientRect;
    GetClientRect(&clientRect);
    int dx, dy;
    computeAutoScrollDelta(clientPoint.x, clientPoint.y, clientRect, dx, dy);
    if (dx == 0 && dy == 0) {
        KillTimer(ID_AUTOSCROLL_TIMER);
        isAutoScrollActive_ = false;
        return 0;
    }

    POINT scrollOffset;
    GetScrollOffset(scrollOffset);
    SetScrollOffset(scrollOffset.x + dx, scrollOffset.y + dy);
    GetScrollOffset(scrollOffset);
    canvas_->handleMouseMessage(WM_MOUSEMOVE, MK_LBUTTON, clientPoint, scrollOffset);
    return 0;
}

LRESULT CImageEditorView::OnCreate(UINT, WPARAM, LPARAM, BOOL&) {
    backgroundBrush_.CreateSolidBrush(GetSysColor(COLOR_APPWORKSPACE));
    CClientDC hdc(m_hWnd);
    dpiScaleX_ = GetDeviceCaps(hdc, LOGPIXELSX) / 96.0f;
    dpiScaleY_ = GetDeviceCaps(hdc, LOGPIXELSY) / 96.0f;
    return 0;
}

void CImageEditorView::updateMagnifier(POINT clientPoint) {
    if (!magnifier_ || !magnifier_->IsWindow() || !canvas_ || !canvas_->currentDocument())
        return;
    CRect client;
    GetClientRect(client);
    if (client.PtInRect(clientPoint) && canvas_->containsClientPoint(clientPoint))
        magnifier_->sample(canvas_->previewBitmap(), canvas_->clientToImage(clientPoint));
}

void CImageEditorView::setCanvas(Canvas* canvas, MagnifierWindow& magnifier) {
    magnifier_ = &magnifier;
    canvas_ = canvas;
    if (canvas_) {
        canvasSizeChanged();
        canvas_->setDpi(dpiScaleX_, dpiScaleY_);
        canvas_->setCallback(this);
        canvas_->setDrawingToolType(DrawingToolType::dtRectangle);
    }
}

LRESULT CImageEditorView::OnMouse(UINT message, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    const bool isMiddleClick = message == WM_MBUTTONDOWN || message == WM_MBUTTONDBLCLK;
    bHandled = !isMiddleClick && message != WM_RBUTTONUP && message != WM_CAPTURECHANGED;
    if (!canvas_) {
        return 0;
    }

    POINT clientPoint { };
    if (message != WM_CAPTURECHANGED) {
        clientPoint = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    }
    POINT scrollOffset;
    GetScrollOffset(scrollOffset);
    const bool handled = canvas_->handleMouseMessage(message, wParam, clientPoint, scrollOffset);
    if (magnifier_ && (message == WM_LBUTTONUP || message == WM_CAPTURECHANGED))
        magnifier_->finishDrawing();
    if (isMiddleClick) {
        bHandled = handled;
        return 0;
    }

    if (message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN) {
        // A pending repaint will sample the completed stroke from the refreshed canvas buffer.
        if (!GetUpdateRect(nullptr, FALSE))
            updateMagnifier(clientPoint);
        POINT screenPoint = clientPoint;
        ClientToScreen(&screenPoint);
        if (magnifier_)
            magnifier_->trackCursor(screenPoint, canvas_->isDrawing());
        const DWORD now = GetTickCount();
        const DWORD elapsed = now - lastCursorTick_;
        if (message == WM_LBUTTONDOWN) {
            velLeadX_ = velLeadY_ = 0.0;
        } else if (elapsed > 0 && elapsed < 200) {
            const double vx = static_cast<double>(screenPoint.x - lastCursorScreen_.x) / elapsed;
            const double vy = static_cast<double>(screenPoint.y - lastCursorScreen_.y) / elapsed;
            velLeadX_ = velLeadX_ * 0.6 + vx * 0.4;
            velLeadY_ = velLeadY_ * 0.6 + vy * 0.4;
        }
        lastCursorScreen_ = screenPoint;
        lastCursorTick_ = now;
    }

    RECT clientRect;
    GetClientRect(&clientRect);
    const bool autoScroll = canvas_->isDrawing() && !PtInRect(&clientRect, clientPoint);
    if (autoScroll && !isAutoScrollActive_) {
        isAutoScrollActive_ = SetTimer(ID_AUTOSCROLL_TIMER, AUTOSCROLL_INTERVAL_MS) != 0;
    } else if (!autoScroll && isAutoScrollActive_) {
        KillTimer(ID_AUTOSCROLL_TIMER);
        isAutoScrollActive_ = false;
    }
    return 0;
}

LRESULT CImageEditorView::OnMouseWheel(UINT message, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    POINT clientPoint = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    ScreenToClient(&clientPoint);
    POINT scrollOffset;
    GetScrollOffset(scrollOffset);
    bHandled = canvas_ && canvas_->handleMouseMessage(message, wParam, clientPoint, scrollOffset);
    return 0;
}

double CImageEditorView::positionalSpeed(int distOutside) {
    constexpr double SPEED_MULTIPLIER = 1.15;
    return distOutside * SPEED_MULTIPLIER;
}

void CImageEditorView::computeAutoScrollDelta(int cx, int cy, const RECT& rc, int& dx, int& dy) const {
    double fx = 0, fy = 0;

    if (cx < rc.left)        fx = -positionalSpeed(rc.left - cx);
    else if (cx >= rc.right) fx =  positionalSpeed(cx - rc.right + 1);

    if (cy < rc.top)          fy = -positionalSpeed(rc.top - cy);
    else if (cy >= rc.bottom) fy =  positionalSpeed(cy - rc.bottom + 1);

    // Use cursor velocity only when the cursor is moving farther outside the view.
    constexpr double VELOCITY_SCALE = 40.0;
    if (fx != 0 && ((fx > 0) == (velLeadX_ > 0)))
        fx += velLeadX_ * VELOCITY_SCALE;
    if (fy != 0 && ((fy > 0) == (velLeadY_ > 0)))
        fy += velLeadY_ * VELOCITY_SCALE;

    dx = int(fx);
    dy = int(fy);
}

void CImageEditorView::updateView(Canvas* canvas, Gdiplus::Rect rect, bool fullRender) {
    if (fullRender) {
        Invalidate();
        return;
    }

    POINT scrollOffset;
    GetScrollOffset(scrollOffset);
    canvas->setScrollOffset(scrollOffset);
    const POINT topLeft = canvas->imageToClient({ rect.X, rect.Y });
    POINT bottomRight = canvas->imageToClient({ rect.GetRight(), rect.GetBottom() });
    if (canvas->getZoomFactor() < 1) {
        // Include the last destination pixel when a source edge falls between screen pixels.
        ++bottomRight.x;
        ++bottomRight.y;
    }
    const RECT clientRect = { topLeft.x, topLeft.y, bottomRight.x, bottomRight.y };
    InvalidateRect(&clientRect);
}

LRESULT CImageEditorView::OnEraseBackground(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
    bHandled = true;
    return 1;
}

LRESULT CImageEditorView::OnContextMenu(UINT, WPARAM wParam, LPARAM lParam, BOOL&) {
    if (auto* element = canvas_ ? canvas_->activeTextElement() : nullptr) {
        element->getInputBox()->handleMessage(WM_CONTEXTMENU, wParam, lParam);
    }
    return 0;
}

LRESULT CImageEditorView::OnSetCursor(UINT, WPARAM, LPARAM, BOOL&) {
    updateCanvasCursor();
    return 0;
}

LRESULT CImageEditorView::onDpiChanged(UINT, WPARAM wParam, LPARAM, BOOL&) {
    updateCanvasCursor(LOWORD(wParam));
    return 0;
}

void CImageEditorView::updateCanvasCursor(UINT dpi) {
    POINT cursorPoint;
    if (!canvas_ || !GetCursorPos(&cursorPoint) || WindowFromPoint(cursorPoint) != m_hWnd) {
        return;
    }

    ScreenToClient(&cursorPoint);
    POINT scrollOffset;
    GetScrollOffset(scrollOffset);
    canvas_->setScrollOffset(scrollOffset);

    const bool insideCanvas = canvas_->containsClientPoint(cursorPoint);
    if (insideCanvas && !canvas_->isDrawing()) {
        if (auto* textElement = canvas_->activeTextElement()) {
            const POINT imagePoint = canvas_->clientToImage(cursorPoint);
            const auto inputRect = textElement->getInputBoxRect();
            if (inputRect.Contains(imagePoint.x, imagePoint.y)
                && textElement->getInputBox()->setMouseCursor(
                    { imagePoint.x - inputRect.X, imagePoint.y - inputRect.Y })) {
                return;
            }
        }
    }

    auto cursorType = insideCanvas ? canvas_->getCursor() : CursorType::ctDefault;
    if (cursorType == CursorType::ZOOM_IN && (GetKeyState(VK_CONTROL) & 0x8000)) {
        cursorType = CursorType::ZOOM_OUT;
    }
    SetCursor(getCachedCursor(cursorType, dpi));
}

LRESULT CImageEditorView::OnKeyDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/)
{
    if (auto* textElement = canvas_ ? canvas_->activeTextElement() : nullptr)
        return textElement->getInputBox()->handleMessage(uMsg, wParam, lParam);
    // The following magnifier passes mouse clicks through to the canvas.
    if (magnifier_ && magnifier_->IsWindow() && magnifier_->IsWindowVisible()
        && (wParam == VK_APPS || (wParam == VK_F10 && (::GetKeyState(VK_SHIFT) & 0x8000)))) {
        magnifier_->SendMessage(WM_CONTEXTMENU, reinterpret_cast<WPARAM>(magnifier_->m_hWnd), -1);
        return 0;
    }
    ::SendMessage(GetParent(), uMsg, wParam, lParam);
    return 0;
}

LRESULT CImageEditorView::OnKeyUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/)
{
    if (auto* textElement = canvas_ ? canvas_->activeTextElement() : nullptr)
        return textElement->getInputBox()->handleMessage(uMsg, wParam, lParam);
    ::SendMessage(GetParent(), uMsg, wParam, lParam);
    return 0;
}

LRESULT CImageEditorView::OnTextInput(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    if (auto* textElement = canvas_ ? canvas_->activeTextElement() : nullptr)
        return textElement->getInputBox()->handleMessage(uMsg, wParam, lParam);
    bHandled = FALSE;
    return 0;
}

HCURSOR CImageEditorView::getCachedCursor(CursorType cursorType, UINT dpi) {
    if (cursorType == CursorType::ctColorPicker) {
        return getColorPickerCursor(dpi ? dpi : DPIHelper::GetDpiForWindow(m_hWnd));
    }

    HCURSOR cur = cursorCache_[cursorType];
    int penSize = canvas_->getPenSize();
    if ( cur ) {
        return cur;
    }
    LPCTSTR lpCursorName = 0;
    switch( cursorType ) {
        case CursorType::ctEdit:
            lpCursorName = IDC_IBEAM;
            break;
        case CursorType::ctResizeVertical:
            lpCursorName = IDC_SIZENS;
            break;
        case CursorType::ctResizeHorizontal:
            lpCursorName = IDC_SIZEWE;
            break;
        case CursorType::ctResizeDiagonalMain:
            lpCursorName = IDC_SIZENWSE;
            break;
        case CursorType::ctResizeDiagonalAnti:
            lpCursorName = IDC_SIZENESW;
            break;
        
        case CursorType::ctMove:
            lpCursorName = IDC_SIZEALL;
            break;
        case CursorType::ctCross:
            cur = LoadCursor(_Module.GetModuleInstance(), MAKEINTRESOURCE(IDC_CROSSHAIRCURSOR));
            cursorCache_[cursorType] = cur;
            return cur;
        case CursorType::ZOOM_IN:
        case CursorType::ZOOM_OUT:
            cur = LoadCursor(_Module.GetModuleInstance(),
                             MAKEINTRESOURCE(cursorType == CursorType::ZOOM_OUT ? IDC_ZOOMOUTCURSOR : IDC_ZOOMCURSOR));
            cursorCache_[cursorType] = cur;
            return cur;
        case CursorType::ctBrush:
            if ( brushCursorCache_[penSize] ) {
                return brushCursorCache_[penSize] ;
            }
            cur = createBrushCursor(penSize);
            brushCursorCache_[penSize] = cur;
            return cur;
        default:
            lpCursorName = IDC_ARROW;
    }
    cur = LoadCursor(0, lpCursorName);
    cursorCache_[cursorType] = cur;
    return cur;
}
HCURSOR CImageEditorView::getColorPickerCursor(UINT dpi) {
    constexpr int BASE_CURSOR_SIZE = 32;
    const int size = dpi ? MulDiv(BASE_CURSOR_SIZE, dpi, USER_DEFAULT_SCREEN_DPI) : BASE_CURSOR_SIZE;
    auto& cursor = colorPickerCursorCache_[size];
    if (cursor.IsNull()) {
        cursor = static_cast<HCURSOR>(::LoadImage(_Module.GetModuleInstance(), MAKEINTRESOURCE(IDC_COLORPICKERCURSOR),
                                                  IMAGE_CURSOR, size, size, LR_DEFAULTCOLOR));
    }
    return cursor.IsNull() ? ::LoadCursor(nullptr, IDC_ARROW) : static_cast<HCURSOR>(cursor);
}

HICON CImageEditorView::createBrushCursor(int size)
{
    if ( size < 3) {
        size = 3;
    }
    using namespace Gdiplus;
    size+=1;
    Bitmap bm(size,size, PixelFormat32bppARGB);
    Graphics gr(&bm);
    gr.SetSmoothingMode(SmoothingModeAntiAlias);
    //gr.SetPixelOffsetMode(PixelOffsetModeHalf);

    Pen pen2(Color(100, 100, 100), 3.0f);
    gr.DrawEllipse(&pen2, 1, 1, size - 3, size - 3);

    Pen pen(Color(255, 255, 255), 1.0f);
    gr.DrawEllipse(&pen,1,1,size-3,size-3);
    
    HICON res;
    bm.GetHICON(&res);
    return res;
}

void CImageEditorView::canvasSizeChanged() {
    SetScrollSize(canvas_->getZoomedSize());
    canvas_->setScrollOffset({ });
}

POINT CImageEditorView::canvasZoomChanged(POINT scrollOffset) {
    SetScrollSize(canvas_->getZoomedSize(), TRUE, false);
    SetScrollOffset(scrollOffset);
    GetScrollOffset(scrollOffset);
    return scrollOffset;
}
}
