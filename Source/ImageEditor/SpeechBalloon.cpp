/*
     Uptooda - free application for uploading images/files to the Internet

     Copyright 2007-2025 Sergey Svistunov (zenden2k@gmail.com)

     Licensed under the Apache License, Version 2.0 (the "License");
     you may not use this file except in compliance with the License.
     You may obtain a copy of the License at

     http://www.apache.org/licenses/LICENSE-2.0

     Unless required by applicable law or agreed to in writing, software
     distributed under the License is distributed on an "AS IS" BASIS,
     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
     See the License for the specific language governing permissions and
     limitations under the License.
*/

#include "SpeechBalloon.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "Canvas.h"
#include "InputBox.h"

namespace ImageEditor {

namespace {
constexpr int TEXT_PADDING = 10;
constexpr int MIN_BORDER_TEXT_GAP = 3;
constexpr int MIN_TAIL_DEPTH = 18;
constexpr int MIN_TAIL_BASE_HALF_WIDTH = 6;
constexpr float TAIL_WIDTH_LENGTH_SCALE = 0.25f;
constexpr int CORNER_RADIUS = 14;
constexpr int DEFAULT_INPUT_WIDTH = 80;
constexpr int DEFAULT_INPUT_HEIGHT = 20;
constexpr int TEXT_LINE_VERTICAL_MARGIN = 4;

int GetStrokeInset(int borderWidth) {
    return (borderWidth + 1) / 2;
}

int GetContentInset(int borderInset) {
    // Keep the text rectangle clear of the rounded inner corners.
    return (std::max)(TEXT_PADDING, borderInset + MIN_BORDER_TEXT_GAP);
}

bool HasHorizontalTail(int width, int height, int extraWidth, int extraHeight) {
    if ((std::max)(extraWidth, extraHeight) < MIN_TAIL_DEPTH) {
        return width >= height;
    }
    return extraWidth >= extraHeight;
}

int ClampValue(int value, int minValue, int maxValue) {
    if (maxValue < minValue) {
        return (minValue + maxValue) / 2;
    }
    return (std::max)(minValue, (std::min)(value, maxValue));
}
}

SpeechBalloon::SpeechBalloon(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX,
                             int endY) :
    TextElement(canvas, std::move(options), startX, startY, endX, endY, true),
    shape_(static_cast<SpeechBalloonShape>(options_->get<int>(OptionId::SHAPE))) {
    fillBackground_ = true;
}

void SpeechBalloon::applyOption(OptionId id, DWORD fontMask, bool restoring) {
    TextElement::applyOption(id, fontMask, restoring);
    if (id == OptionId::SHAPE)
        setShape(static_cast<SpeechBalloonShape>(options_->get<int>(id)), !restoring);
}

void SpeechBalloon::render(Painter* gr) {
    using namespace Gdiplus;
    if (!gr) {
        return;
    }

    drawDashedRectangle_ = isSelected() || firstEdit_;
    if (firstEdit_ && !isSelected()) {
        // Only the dashed overlay is visible while the initial bounds are being drawn.
        return;
    }

    renderShape(gr);
    if (hasRenderableText()) {
        const Rect inputRect = getInputBoxRect();
        if (!inputRect.IsEmptyArea()) {
            renderText(gr, inputRect);
        }
    }
}

void SpeechBalloon::renderShape(Painter* gr) {
    using namespace Gdiplus;
    if (firstEdit_ && !isSelected())
        return;
    const int borderWidth = getBorderWidth();
    const int borderInset = GetStrokeInset(borderWidth);
    const Geometry geometry = getGeometry(borderInset);
    const int radius = (std::min)(CORNER_RADIUS, (std::min)(geometry.BubbleRect.Width, geometry.BubbleRect.Height) / 3);

    GraphicsPath bubblePath;
    if (shape_ == SpeechBalloonShape::ELLIPSE) {
        addEllipsePath(bubblePath, geometry);
    } else {
        addRoundedRectanglePath(bubblePath, geometry, radius);
    }

    const auto previous = gr->GetSmoothingMode();
    gr->SetSmoothingMode(SmoothingModeAntiAlias8x8);
    SolidBrush backgroundBrush(backgroundColor_);
    gr->FillPath(&backgroundBrush, &bubblePath);

    Pen borderPen(color_, static_cast<REAL>(borderWidth));
    borderPen.SetLineJoin(LineJoinRound);
    gr->DrawPath(&borderPen, &bubblePath);
    gr->SetSmoothingMode(previous);
}

void SpeechBalloon::resize(int width, int height) {
    const RECT oldPaintRect = getPaintBoundingRect();
    if (firstEdit_ && !inputBox_) {
        expandToFitInput(width, height);
    }
    width = (std::max)(1, width);
    height = (std::max)(1, height);
    const int directionX = endPoint_.x < startPoint_.x ? -1 : 1;
    const int directionY = endPoint_.y < startPoint_.y ? -1 : 1;
    endPoint_.x = startPoint_.x + directionX * (width - 1);
    endPoint_.y = startPoint_.y + directionY * (height - 1);

    updateAfterResize(oldPaintRect);
}

void SpeechBalloon::setPenSize(int penSize) {
    DrawingElement::setPenSize(penSize);
    if (inputBox_) {
        const Gdiplus::Rect inputRect = getInputBoxRect();
        inputBox_->resize(inputRect.X, inputRect.Y, inputRect.Width, inputRect.Height, grips_);
        inputBox_->invalidate();
    }
}

ElementType SpeechBalloon::getType() const {
    return ElementType::etSpeechBalloon;
}

SpeechBalloonShape SpeechBalloon::getShape() const {
    return shape_;
}

void SpeechBalloon::setShape(SpeechBalloonShape shape, bool fitToInput) {
    shape_ = shape;
    int width = getWidth();
    int height = getHeight();
    if (fitToInput) {
        expandToFitInput(width, height);
    }
    resize(width, height);

    if (fitToInput && inputBox_) {
        // Record pending text edits separately without closing the input box.
        storeText(true);
    }
}

Gdiplus::Rect SpeechBalloon::getInputBoxRect() {
    const int borderInset = GetStrokeInset(getBorderWidth());
    const int contentInset = GetContentInset(borderInset);
    const Gdiplus::Rect bubbleRect = getGeometry(borderInset).BubbleRect;
    const double scale = shape_ == SpeechBalloonShape::ELLIPSE ? std::numbers::sqrt2 : 1.0;
    const int availableWidth = (std::max)(0, static_cast<int>(bubbleRect.Width / scale) - contentInset * 2);
    const int availableHeight = (std::max)(0, static_cast<int>(bubbleRect.Height / scale) - contentInset * 2);
    const Gdiplus::Size inputSize = getInputSize();
    const int inputWidth = (std::min)(inputSize.Width, availableWidth);
    const int inputHeight = (std::min)(inputSize.Height, availableHeight);
    return { bubbleRect.X + (bubbleRect.Width - inputWidth) / 2, bubbleRect.Y + (bubbleRect.Height - inputHeight) / 2,
             inputWidth, inputHeight };
}

void SpeechBalloon::onControlResized(int width, int height) {
    measuredInputSize_ = { (std::max)(1, width), (std::max)(1, height) };
    int newWidth = getWidth();
    int newHeight = getHeight();
    expandToFitInput(newWidth, newHeight);
    resize(newWidth, newHeight);
}

Gdiplus::Size SpeechBalloon::getInputSize() const {
    if (measuredInputSize_.Width > 0) {
        return measuredInputSize_;
    }
    const int fontHeight = std::abs(font_.lfHeight);
    return { DEFAULT_INPUT_WIDTH, fontHeight > 0 ? fontHeight + TEXT_LINE_VERTICAL_MARGIN : DEFAULT_INPUT_HEIGHT };
}

Gdiplus::Size SpeechBalloon::getBodySize(int contentInset) const {
    const Gdiplus::Size inputSize = getInputSize();
    // The centered, padded input rectangle fits inside the ellipse at 45 degrees.
    const double scale = shape_ == SpeechBalloonShape::ELLIPSE ? std::numbers::sqrt2 : 1.0;
    return { static_cast<int>(std::ceil((inputSize.Width + contentInset * 2) * scale)),
             static_cast<int>(std::ceil((inputSize.Height + contentInset * 2) * scale)) };
}

void SpeechBalloon::expandToFitInput(int& width, int& height) const {
    const int borderInset = GetStrokeInset((std::max)(1, penSize_));
    const Gdiplus::Size bodySize = getBodySize(GetContentInset(borderInset));
    const int outerInset = borderInset * 2 + 1;
    const int minWidth = bodySize.Width + outerInset;
    const int minHeight = bodySize.Height + outerInset;
    const bool horizontalTail = HasHorizontalTail(width, height, width - minWidth, height - minHeight);
    width = (std::max)(width, minWidth + (horizontalTail ? MIN_TAIL_DEPTH : 0));
    height = (std::max)(height, minHeight + (horizontalTail ? 0 : MIN_TAIL_DEPTH));
}

int SpeechBalloon::getBorderWidth() const {
    const int maxBorderWidth = (std::max)(1, (std::min)(getWidth() - 1, getHeight() - 1));
    return (std::min)((std::max)(1, penSize_), maxBorderWidth);
}

SpeechBalloon::Geometry SpeechBalloon::getGeometry(int inset) {
    const int maxInset = (std::max)(0, ((std::min)(getWidth(), getHeight()) - 1) / 2);
    inset = (std::min)((std::max)(0, inset), maxInset);
    const int x = getX() + inset;
    const int y = getY() + inset;
    const int width = (std::max)(1, getWidth() - inset * 2 - 1);
    const int height = (std::max)(1, getHeight() - inset * 2 - 1);
    const auto bodySize = getBodySize(GetContentInset(GetStrokeInset(getBorderWidth())));
    const bool horizontalTail = HasHorizontalTail(width, height, width - bodySize.Width, height - bodySize.Height);
    const int bubbleWidth = (std::min)(bodySize.Width, horizontalTail ? (std::max)(1, width - MIN_TAIL_DEPTH) : width);
    const int bubbleHeight
        = (std::min)(bodySize.Height, horizontalTail ? height : (std::max)(1, height - MIN_TAIL_DEPTH));
    const bool pointsRight = startPoint_.x <= endPoint_.x;
    const bool pointsDown = startPoint_.y <= endPoint_.y;

    Geometry result;
    result.TailTip = { pointsRight ? x : x + width, pointsDown ? y : y + height };
    result.BubbleRect = { pointsRight ? x + width - bubbleWidth : x, pointsDown ? y + height - bubbleHeight : y,
                          bubbleWidth, bubbleHeight };
    result.TailBaseHalfWidth = MIN_TAIL_BASE_HALF_WIDTH + inset;
    // Measure the span from the tip to the body's bounding rectangle.
    const float tailLength
        = std::hypot(static_cast<float>(width - bubbleWidth), static_cast<float>(height - bubbleHeight));
    const float lengthRatio = tailLength / MIN_TAIL_DEPTH;
    result.TailLengthWidthScale = 1.0f + TAIL_WIDTH_LENGTH_SCALE * std::log((std::max)(1.0f, lengthRatio / 3.0f));
    const int scaledBaseHalfWidth
        = static_cast<int>(std::lround(result.TailBaseHalfWidth * result.TailLengthWidthScale));
    const int cornerRadius = (std::min)(CORNER_RADIUS, (std::min)(bubbleWidth, bubbleHeight) / 3);
    if (horizontalTail) {
        result.Side = pointsRight ? TailSide::LEFT : TailSide::RIGHT;
        const int baseHalfWidth
            = (std::min)(scaledBaseHalfWidth, (std::max)(0, (result.BubbleRect.Height - cornerRadius * 2) / 2));
        const int attachmentY = ClampValue(startPoint_.y, result.BubbleRect.Y + cornerRadius + baseHalfWidth,
                                           result.BubbleRect.GetBottom() - cornerRadius - baseHalfWidth);
        const int attachmentX = pointsRight ? result.BubbleRect.X : result.BubbleRect.GetRight();
        result.TailBaseStart = { attachmentX, attachmentY - baseHalfWidth };
        result.TailBaseEnd = { attachmentX, attachmentY + baseHalfWidth };
    } else {
        result.Side = pointsDown ? TailSide::TOP : TailSide::BOTTOM;
        const int baseHalfWidth
            = (std::min)(scaledBaseHalfWidth, (std::max)(0, (result.BubbleRect.Width - cornerRadius * 2) / 2));
        const int attachmentX = ClampValue(startPoint_.x, result.BubbleRect.X + cornerRadius + baseHalfWidth,
                                           result.BubbleRect.GetRight() - cornerRadius - baseHalfWidth);
        const int attachmentY = pointsDown ? result.BubbleRect.Y : result.BubbleRect.GetBottom();
        result.TailBaseStart = { attachmentX - baseHalfWidth, attachmentY };
        result.TailBaseEnd = { attachmentX + baseHalfWidth, attachmentY };
    }
    return result;
}

void SpeechBalloon::addEllipsePath(Gdiplus::GraphicsPath& path, const Geometry& geometry) {
    using namespace Gdiplus;
    const Rect& rect = geometry.BubbleRect;
    const REAL radiusX = rect.Width / 2.0f;
    const REAL radiusY = rect.Height / 2.0f;
    const REAL tipX = (geometry.TailTip.X - rect.X - radiusX) / radiusX;
    const REAL tipY = (geometry.TailTip.Y - rect.Y - radiusY) / radiusY;
    const REAL distance = std::hypot(tipX, tipY);
    if (distance <= 1.0f) {
        path.AddEllipse(rect);
        return;
    }

    // Pick both attachment points on the arc visible from the tail tip.
    const REAL angle = std::atan2(tipY, tipX);
    const REAL arcScale = std::hypot(radiusX * std::sin(angle), radiusY * std::cos(angle));
    const REAL maxHalfAngle = std::acos(1.0f / distance) * 0.9f;
    const REAL baseHalfAngle = (std::min)(geometry.TailBaseHalfWidth / arcScale, maxHalfAngle);
    // The width of the tail base is proportional to the sine of the half angle.
    constexpr REAL ELLIPSE_TAIL_WIDTH_SCALE = 1.1f;
    const REAL widthScale = ELLIPSE_TAIL_WIDTH_SCALE * geometry.TailLengthWidthScale;
    const REAL halfAngle = std::asin((std::min)(widthScale * std::sin(baseHalfAngle), std::sin(maxHalfAngle)));
    constexpr REAL DEGREES_PER_RADIAN = 180.0f / std::numbers::pi_v<REAL>;
    // GDI+ takes polar angles, while the attachment angles above parametrize a unit circle.
    const auto polarAngle = [radiusX, radiusY](REAL parameter) {
        return std::atan2(radiusY * std::sin(parameter), radiusX * std::cos(parameter)) * DEGREES_PER_RADIAN;
    };
    const REAL startAngle = polarAngle(angle + halfAngle);
    const REAL tailArc = polarAngle(angle - halfAngle) - startAngle;
    const REAL sweepAngle = tailArc > 0.0f ? tailArc : tailArc + 360.0f;

    path.AddArc(rect, startAngle, sweepAngle);
    PointF edge;
    path.GetLastPoint(&edge);
    path.AddLine(edge, PointF(static_cast<REAL>(geometry.TailTip.X), static_cast<REAL>(geometry.TailTip.Y)));
    path.CloseFigure();
}

void SpeechBalloon::addRoundedRectanglePath(Gdiplus::GraphicsPath& path, const Geometry& geometry, int radius) {
    const Gdiplus::Rect& rect = geometry.BubbleRect;
    radius = (std::max)(0, (std::min)(radius, (std::min)(rect.Width, rect.Height) / 2));
    const int diameter = radius * 2;
    const int left = rect.X;
    const int top = rect.Y;
    const int right = rect.GetRight();
    const int bottom = rect.GetBottom();

    path.StartFigure();
    path.AddLine(left + radius, top, geometry.Side == TailSide::TOP ? geometry.TailBaseStart.X : right - radius, top);
    if (geometry.Side == TailSide::TOP) {
        path.AddLine(geometry.TailBaseStart, geometry.TailTip);
        path.AddLine(geometry.TailTip, geometry.TailBaseEnd);
        path.AddLine(geometry.TailBaseEnd.X, top, right - radius, top);
    }
    if (radius > 0) {
        path.AddArc(right - diameter, top, diameter, diameter, 270.0f, 90.0f);
    }

    path.AddLine(right, top + radius, right,
                 geometry.Side == TailSide::RIGHT ? geometry.TailBaseStart.Y : bottom - radius);
    if (geometry.Side == TailSide::RIGHT) {
        path.AddLine(geometry.TailBaseStart, geometry.TailTip);
        path.AddLine(geometry.TailTip, geometry.TailBaseEnd);
        path.AddLine(right, geometry.TailBaseEnd.Y, right, bottom - radius);
    }
    if (radius > 0) {
        path.AddArc(right - diameter, bottom - diameter, diameter, diameter, 0.0f, 90.0f);
    }

    path.AddLine(right - radius, bottom, geometry.Side == TailSide::BOTTOM ? geometry.TailBaseEnd.X : left + radius,
                 bottom);
    if (geometry.Side == TailSide::BOTTOM) {
        path.AddLine(geometry.TailBaseEnd, geometry.TailTip);
        path.AddLine(geometry.TailTip, geometry.TailBaseStart);
        path.AddLine(geometry.TailBaseStart.X, bottom, left + radius, bottom);
    }
    if (radius > 0) {
        path.AddArc(left, bottom - diameter, diameter, diameter, 90.0f, 90.0f);
    }

    path.AddLine(left, bottom - radius, left, geometry.Side == TailSide::LEFT ? geometry.TailBaseEnd.Y : top + radius);
    if (geometry.Side == TailSide::LEFT) {
        path.AddLine(geometry.TailBaseEnd, geometry.TailTip);
        path.AddLine(geometry.TailTip, geometry.TailBaseStart);
        path.AddLine(left, geometry.TailBaseStart.Y, left, top + radius);
    }
    if (radius > 0) {
        path.AddArc(left, top, diameter, diameter, 180.0f, 90.0f);
    }
    path.CloseFigure();
}
}
