#pragma once

#include <optional>

#include "AbstractDrawingTool.h"
#include "BrushStroke.h"

namespace ImageEditor {

class BrushTool : public AbstractDrawingTool {
public:
    explicit BrushTool(Canvas* canvas, float opacity = 1.0f);
    void beginDraw(int x, int y) override;
    void continueDraw(int x, int y, DWORD flags) override;
    void endDraw(int x, int y) override;
    bool applyOperation() override;
    void render(Painter* gr) override;
    CursorType getCursor(int x, int y) override;

private:
    float opacity_;
    std::optional<BrushStroke> stroke_;
    AffectedSegments segments_;
    bool horizontal_ = false;
};

}
