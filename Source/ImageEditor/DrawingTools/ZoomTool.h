#ifndef IMAGEEDITOR_ZOOMTOOL_H
#define IMAGEEDITOR_ZOOMTOOL_H

#include "AbstractDrawingTool.h"

namespace ImageEditor {

class ZoomTool : public AbstractDrawingTool {
public:
    explicit ZoomTool(Canvas* canvas);

    bool handleClientMouseMessage(UINT message, WPARAM wParam, POINT clientPoint, POINT scrollOffset) override;
    void continueDraw(int x, int y, DWORD flags) override;
    void render(Painter* gr) override;
    CursorType getCursor(int x, int y) override;
};

}

#endif
