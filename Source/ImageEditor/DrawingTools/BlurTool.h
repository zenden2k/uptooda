#pragma once

#include "AbstractDrawingTool.h"

namespace ImageEditor {

#if GDIPVER >= 0x0110
class BlurTool : public AbstractDrawingTool {
public:
    explicit BlurTool(Canvas* canvas);
    void beginDraw(int x, int y) override;
    void continueDraw(int x, int y, DWORD flags) override;
    void endDraw(int x, int y) override;
    void render(Painter*) override {
    }
    CursorType getCursor(int, int) override {
        return CursorType::ctBrush;
    }

private:
    void drawLine(int x0, int y0, int x1, int y1);
    POINT oldPoint_ { -1, -1 };
    AffectedSegments segments_;
    Gdiplus::Region affectedRegion_;
};
#endif

}
