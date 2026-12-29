#pragma once

#include "BrushStroke.h"

namespace ImageEditor {

class MarkerStroke : public BrushStroke {
public:
    static constexpr float OPACITY = 0.4f;
    MarkerStroke(Gdiplus::Color color, int width) : BrushStroke(color, width, OPACITY) {
    }
};

}
