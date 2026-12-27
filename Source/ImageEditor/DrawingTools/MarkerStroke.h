#pragma once

#include <algorithm>
#include <vector>

#include "3rdpart/GdiPlusH.h"

namespace ImageEditor {

class MarkerStroke {
public:
    MarkerStroke(Gdiplus::Color color, int width) :
        color_(static_cast<BYTE>(color.GetA() * OPACITY + 0.5f), color.GetR(), color.GetG(), color.GetB()),
        width_(width) {
    }

    RECT addPoint(int x, int y, bool horizontal = false) {
        const auto previous = points_.empty() ? Gdiplus::Point(x, y) : points_.back();
        if (horizontal)
            y = previous.Y;
        if (!points_.empty() && x == previous.X && y == previous.Y)
            return { };

        points_.emplace_back(x, y);
        // Include the antialiased fringe of both round caps.
        const int padding = width_ / 2 + 1;
        return { std::min(previous.X, x) - padding, std::min(previous.Y, y) - padding,
                 std::max(previous.X, x) + padding + 1, std::max(previous.Y, y) + padding + 1 };
    }

    void draw(Gdiplus::Graphics& graphics) const {
        using namespace Gdiplus;
        if (points_.empty())
            return;

        const auto state = graphics.Save();
        graphics.SetSmoothingMode(SmoothingModeAntiAlias8x8);
        graphics.SetCompositingMode(CompositingModeSourceOver);
        if (points_.size() == 1) {
            SolidBrush brush(color_);
            const auto& point = points_.front();
            if (width_ == 1) {
                graphics.SetSmoothingMode(SmoothingModeNone);
                graphics.FillRectangle(&brush, point.X, point.Y, 1, 1);
            } else {
                const auto diameter = static_cast<REAL>(width_);
                graphics.FillEllipse(&brush, point.X - diameter / 2, point.Y - diameter / 2, diameter, diameter);
            }
        } else {
            // A single polyline keeps joins and self-intersections at the same opacity.
            Pen pen(color_, static_cast<REAL>(width_));
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            graphics.DrawLines(&pen, points_.data(), static_cast<INT>(points_.size()));
        }
        graphics.Restore(state);
    }

private:
    static constexpr float OPACITY = 0.4f;

    Gdiplus::Color color_;
    int width_;
    std::vector<Gdiplus::Point> points_;
};

}
