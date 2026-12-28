#ifndef IMAGEEDITOR_IMAGEEDITORVIEW_H
#define IMAGEEDITOR_IMAGEEDITORVIEW_H

// ImageEditorView.h : interface of the CImageEditorView class
//
/////////////////////////////////////////////////////////////////////////////
#include <map>
#include "Gui/Constants.h"
#include "ImageEditor/Canvas.h"
#include <atlscrl.h>
#pragma once

namespace ImageEditor {

class MagnifierWindow;

class CImageEditorView : public CScrollWindowImpl<CImageEditorView>, public ImageEditor::Canvas::Callback
{
    public:
        typedef CScrollWindowImpl<CImageEditorView> TBase;
        DECLARE_WND_CLASS_EX(L"CImageEditorView", CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS, COLOR_APPWORKSPACE)
        enum { ID_AUTOSCROLL_TIMER = 100, AUTOSCROLL_INTERVAL_MS = 15  };
        BOOL PreTranslateMessage(MSG* pMsg);

        BEGIN_MSG_MAP(CImageEditorView)
        MESSAGE_HANDLER(WM_CREATE, OnCreate)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouse)
        MESSAGE_HANDLER(WM_LBUTTONDOWN, OnMouse)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnMouse)
        MESSAGE_HANDLER(WM_MBUTTONDOWN, OnMouse)
        MESSAGE_HANDLER(WM_MBUTTONDBLCLK, OnMouse)
        MESSAGE_HANDLER(WM_RBUTTONUP, OnMouse)
        MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnMouse)
        MESSAGE_HANDLER(WM_CAPTURECHANGED, OnMouse)
        MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
        MESSAGE_HANDLER(WM_CONTEXTMENU, OnContextMenu)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_MY_DPICHANGED, onDpiChanged)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_KEYUP, OnKeyUp)
        MESSAGE_HANDLER(WM_SYSKEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_SYSKEYUP, OnKeyUp)
        MESSAGE_HANDLER(WM_CHAR, OnTextInput)
        MESSAGE_HANDLER(WM_DEADCHAR, OnTextInput)
        MESSAGE_HANDLER(WM_UNICHAR, OnTextInput)
        MESSAGE_HANDLER(WM_SYSCHAR, OnTextInput)
        MESSAGE_HANDLER(WM_SYSDEADCHAR, OnTextInput)
        MESSAGE_HANDLER(WM_IME_STARTCOMPOSITION, OnTextInput)
        MESSAGE_HANDLER(WM_IME_COMPOSITION, OnTextInput)
        MESSAGE_HANDLER(WM_IME_ENDCOMPOSITION, OnTextInput)
        MESSAGE_HANDLER(WM_IME_CHAR, OnTextInput)
        MESSAGE_HANDLER(WM_IME_NOTIFY, OnTextInput)
        MESSAGE_HANDLER(WM_IME_REQUEST, OnTextInput)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        REFLECT_NOTIFICATIONS()
        CHAIN_MSG_MAP(TBase);
        END_MSG_MAP()

        void setCanvas(Canvas* canvas, MagnifierWindow& magnifier);
        void updateView(Canvas* canvas, Gdiplus::Rect rect, bool fullRender) override;

    protected:
        LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&);
        LRESULT OnTimer(UINT, WPARAM wParam, LPARAM, BOOL&);
        LRESULT OnCreate(UINT, WPARAM, LPARAM, BOOL&);
        LRESULT OnMouse(UINT message, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
        LRESULT OnMouseWheel(UINT message, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
        LRESULT OnEraseBackground(UINT, WPARAM, LPARAM, BOOL& bHandled);
        LRESULT OnContextMenu(UINT, WPARAM wParam, LPARAM lParam, BOOL&);
        LRESULT OnSetCursor(UINT, WPARAM, LPARAM, BOOL&);
        LRESULT onDpiChanged(UINT, WPARAM wParam, LPARAM, BOOL&);
        LRESULT OnKeyDown(UINT message, WPARAM wParam, LPARAM lParam, BOOL&);
        LRESULT OnKeyUp(UINT message, WPARAM wParam, LPARAM lParam, BOOL&);
        LRESULT OnTextInput(UINT message, WPARAM wParam, LPARAM lParam, BOOL& bHandled);

        void canvasSizeChanged() override;
        POINT canvasZoomChanged(POINT scrollOffset) override;

    private:
        Canvas* canvas_ = nullptr;
        MagnifierWindow* magnifier_ = nullptr;
        void updateMagnifier(POINT clientPoint);
        std::map<CursorType, CCursor> cursorCache_;
        std::map<int, CCursor> colorPickerCursorCache_;
        std::map<int, CIcon> brushCursorCache_;
        CBrush backgroundBrush_;
        CBitmap paintBuffer_;
        CDC paintBufferDc_;
        SIZE paintBufferSize_ { };
        bool ensurePaintBuffer(HDC dc, SIZE size);
        void paintFrame(HDC dc, const RECT& paintRect, SIZE clientSize);
        void updateCanvasCursor(UINT dpi = 0);
        HCURSOR getCachedCursor(CursorType cursorType, UINT dpi);
        HCURSOR getColorPickerCursor(UINT dpi);
        float dpiScaleX_ = 1.0f;
        float dpiScaleY_ = 1.0f;
        POINT lastCursorScreen_ = { };
        DWORD lastCursorTick_ = 0;
        double velLeadX_ = 0.0;
        double velLeadY_ = 0.0;
        HICON createBrushCursor(int size);
        static double positionalSpeed(int distOutside);
        void computeAutoScrollDelta(int cx, int cy, const RECT& rc, int& dx, int& dy) const;
        bool isAutoScrollActive_ = false;
};

}
#endif // IMAGEEDITOR_IMAGEEDITORVIEW_H
