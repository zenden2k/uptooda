#include "ZoomTool.h"

#include "../Canvas.h"

namespace ImageEditor {

ZoomTool::ZoomTool(Canvas* canvas) : AbstractDrawingTool(canvas) {
}

bool ZoomTool::handleClientMouseMessage(UINT message, WPARAM wParam, POINT clientPoint, POINT scrollOffset) {
    const int leftButtonSteps = (wParam & MK_CONTROL) ? -1 : 1;
    switch (message) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        canvas_->zoomBySteps(leftButtonSteps, clientPoint, scrollOffset);
        return true;
    case WM_RBUTTONUP:
        canvas_->zoomBySteps(-leftButtonSteps, clientPoint, scrollOffset);
        return true;
    default:
        return false;
    }
}

void ZoomTool::continueDraw(int, int, DWORD) {
}

void ZoomTool::render(Painter*) {
}

CursorType ZoomTool::getCursor(int, int) {
    return CursorType::ZOOM_IN;
}

}
