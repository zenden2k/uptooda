#pragma once

#include <optional>

#include "AbstractDrawingTool.h"
#include "MarkerStroke.h"

namespace ImageEditor {

class MarkerTool : public AbstractDrawingTool {
public:
    explicit MarkerTool(Canvas* canvas);
    void beginDraw(int x, int y) override;
    void continueDraw(int x, int y, DWORD flags) override;
    void endDraw(int x, int y) override;
    bool applyOperation() override;
    void render(Painter* gr) override;
    CursorType getCursor(int x, int y) override;

private:
    std::optional<MarkerStroke> stroke_;
    AffectedSegments segments_;
    bool horizontal_ = false;
};

}
