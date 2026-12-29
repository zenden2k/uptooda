#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "3rdpart/GdiPlusH.h"

namespace ImageEditor {

class BrushStroke {
public:
    BrushStroke(Gdiplus::Color color, int width, float opacity = 1.0f) :
        color_(static_cast<BYTE>(color.GetA() * opacity + 0.5f), color.GetR(), color.GetG(), color.GetB()),
        width_(width) {
    }

    RECT addPoint(int x, int y, bool horizontal = false) {
        const auto previous
            = points_.empty() ? Gdiplus::PointF(static_cast<float>(x), static_cast<float>(y)) : points_.back();
        if (horizontal)
            y = static_cast<int>(previous.Y);
        if (!points_.empty() && x == previous.X && y == previous.Y)
            return { };

        const Gdiplus::PointF next(static_cast<float>(x), static_cast<float>(y));
        auto start = previous;
        if (points_.size() >= 2 && !horizontal && !lastHorizontal_) {
            // Filter only the middle sample so the live endpoint stays under the cursor.
            const auto offset = (previousRaw_ - previous) + (next - previous);
            const float distance = std::hypot(offset.X, offset.Y);
            if (distance > 0) {
                constexpr float MAX_SHIFT = 1.5f;
                const float weight = std::min(0.25f, MAX_SHIFT / distance);
                points_.back() = { previous.X + weight * offset.X, previous.Y + weight * offset.Y };

                // Repaint the preceding segment as its endpoint has moved.
                start = points_[points_.size() - 2];
            }
        }
        previousRaw_ = previous;
        lastHorizontal_ = horizontal;
        points_.push_back(next);
        const auto middle = points_.size() > 1 ? points_[points_.size() - 2] : previous;
        const int padding = width_ / 2 + 1;
        return { static_cast<LONG>(std::floor(std::min({ start.X, previous.X, middle.X, next.X }))) - padding,
                 static_cast<LONG>(std::floor(std::min({ start.Y, previous.Y, middle.Y, next.Y }))) - padding,
                 static_cast<LONG>(std::ceil(std::max({ start.X, previous.X, middle.X, next.X }))) + padding + 1,
                 static_cast<LONG>(std::ceil(std::max({ start.Y, previous.Y, middle.Y, next.Y }))) + padding + 1 };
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
                graphics.FillRectangle(&brush, point.X, point.Y, 1.0f, 1.0f);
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
    Gdiplus::Color color_;
    int width_;
    std::vector<Gdiplus::PointF> points_;
    Gdiplus::PointF previousRaw_;
    bool lastHorizontal_ = false;
};

}
