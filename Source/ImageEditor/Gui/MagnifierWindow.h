#pragma once

#include <array>
#include <optional>
#include <vector>

#include "3rdpart/GdiPlusH.h"
#include "atlheaders.h"

namespace ImageEditor {

class MagnifierWindow : public CWindowImpl<MagnifierWindow> {
public:
    DECLARE_WND_CLASS_EX(L"ImageEditor_Magnifier", 0, -1)

    BEGIN_MSG_MAP(MagnifierWindow)
    MESSAGE_HANDLER(WM_CONTEXTMENU, onContextMenu)
    MESSAGE_HANDLER(WM_SETCURSOR, onSetCursor)
    MESSAGE_HANDLER(WM_LBUTTONDOWN, onMouse)
    MESSAGE_HANDLER(WM_LBUTTONUP, onMouse)
    MESSAGE_HANDLER(WM_MOUSEMOVE, onMouse)
    MESSAGE_HANDLER(WM_MOUSEACTIVATE, onMouseActivate)
    END_MSG_MAP()

    void create(HWND editor, bool followCursor);
    void place(const CRect& view, const CRect& horizontal, const CRect& vertical, const CRect& options, bool windowed);
    void sample(Gdiplus::Bitmap& image, POINT center);
    int diameter() const;
    void trackCursor(POINT cursor, bool drawing);
    void finishDrawing();
    void toggleMagnifier();
    void setFollowCursor(bool followCursor);
    void toggleFollowCursor();
private:
    static constexpr int COUNT = 11;
    using Pixels = std::array<DWORD, COUNT * COUNT>;
    std::optional<Pixels> pixels_;
    int margin_ = 0;
    CPoint grip_;
    std::optional<CPoint> offset_;
    CRect view_ { 0, 0, 0, 0 };
    bool windowed_ = false;
    bool followCursor_ = false;
    HMONITOR cursorMonitor_ = nullptr;
    std::array<CRect, 3> obstacles_;
    CRect cursorArea_ { 0, 0, 0, 0 };
    CPoint preferred_;
    std::vector<DWORD> frame_;

    void moveTo(CPoint target, bool dragging = false);
    bool placeOnMonitor(HMONITOR monitor);
    void avoidCursor(CPoint cursor);
    void prepareFrame();

    void render();
    LRESULT onContextMenu(UINT, WPARAM, LPARAM lParam, BOOL&);
    LRESULT onSetCursor(UINT, WPARAM, LPARAM, BOOL&);
    LRESULT onMouse(UINT message, WPARAM, LPARAM lParam, BOOL&);
    LRESULT onMouseActivate(UINT message, WPARAM, LPARAM lParam, BOOL&);
};

}
