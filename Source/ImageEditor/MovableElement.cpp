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

#include "MovableElement.h"

#include <algorithm>

#include "3rdpart/GdiPlusH.h"
#include "Canvas.h"

namespace ImageEditor {

using namespace Gdiplus;

namespace {
POINT AlignToPixelEdge(POINT position, BoundaryType boundary, float zoomFactor) {
    // At integer magnification, the last screen pixel is one before the next image pixel starts.
    const LONG edgeOffset = std::max(1L, static_cast<LONG>(zoomFactor)) - 1;
    const bool right = boundary == BoundaryType::btRight || boundary == BoundaryType::btTopRight
        || boundary == BoundaryType::btBottomRight;
    const bool bottom = boundary == BoundaryType::btBottom || boundary == BoundaryType::btBottomLeft
        || boundary == BoundaryType::btBottomRight;
    return { position.x + (right ? edgeOffset : 0), position.y + (bottom ? edgeOffset : 0) };
}
}

MovableElement::MovableElement(Canvas* canvas, std::unique_ptr<OptionList> options) : options_(std::move(options)) {
    drawDashedRectangle_ = true;
    startPoint_.x = 0;
    startPoint_.y = 0;
    endPoint_.x = 0;
    endPoint_.y = 0;

    color_ = options_->get<Color>(OptionId::FOREGROUND, Color(0, 0, 0));
    backgroundColor_ = options_->get<Color>(OptionId::BACKGROUND);
    penSize_ = options_->get<int>(OptionId::PEN_SIZE, 1);
    roundingRadius_ = options_->get<int>(OptionId::ROUNDING, 1);
    drawBorder_ = options_->get<bool>(OptionId::BORDER, true);
    isSelected_ = false;
    auto [dpiX, dpiY] = canvas->getDpi();
    gripWidth_ = dpiX * kGripSize;
    gripHeight_ = dpiY * kGripSize;
    grips_.resize(8);
    canvas_ = canvas;
    isMoving_ = false;
    drawDashedRectangleWhenSelected_ = false;
}

void MovableElement::applyOption(OptionId id, DWORD, bool) {
    switch (id) {
    case OptionId::FOREGROUND:
        setColor(options_->get<Color>(id));
        break;
    case OptionId::BACKGROUND:
        setBackgroundColor(options_->get<Color>(id));
        break;
    case OptionId::PEN_SIZE:
        setPenSize(options_->get<int>(id));
        break;
    case OptionId::ROUNDING:
        setRoundingRadius(options_->get<int>(id));
        break;
    case OptionId::BORDER:
        setDrawBorder(options_->get<bool>(id));
        break;
    default:
        break;
    }
}

void MovableElement::render(Painter* gr) {
}

void MovableElement::renderGrips(Painter* gr) {
    const float zoomFactor = canvas_->getZoomFactor();
    if ((isSelected_ && drawDashedRectangleWhenSelected_) || drawDashedRectangle_) {
        const POINT topLeft = canvas_->imageToZoomed({ getX(), getY() });
        const POINT bottomRight
            = AlignToPixelEdge(canvas_->imageToZoomed({ getX() + getWidth() - 1, getY() + getHeight() - 1 }),
                               BoundaryType::btBottomRight, zoomFactor);
        const Rect rect(topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y);
        REAL dashPattern[] = { 4, 4 };
        Pen pen(Color::Black);
        pen.SetDashPattern(dashPattern, 2);
        gr->DrawRectangle(&pen, rect);
        pen.SetColor(Color::White);
        pen.SetDashOffset(3);
        gr->DrawRectangle(&pen, rect);
    }

    if ((isSelected_ || getType() == ElementType::etCrop) && isResizable()) {
        createGrips();
        Pen pen(Color::White);
        SolidBrush brush(Color(10, 10, 10));
        for (const auto& grip : grips_) {
            const POINT center = AlignToPixelEdge(canvas_->imageToZoomed(grip.pt), grip.bt, zoomFactor);
            const int x = center.x - gripWidth_ / 2;
            const int y = center.y - gripHeight_ / 2;
            gr->FillRectangle(&brush, x, y, gripWidth_, gripHeight_);
            gr->DrawRectangle(&pen, x - 1, y - 1, gripWidth_ + 1, gripHeight_ + 1);
        }
    }
}

MovableElement::Grip MovableElement::hitTestGrip(POINT clientPoint) {
    if (!isResizable()) {
        return { };
    }

    createGrips();
    Grip closestGrip;
    LONG closestDistance = LONG_MAX;
    const float zoomFactor = canvas_->getZoomFactor();
    for (const auto& grip : grips_) {
        const POINT center = AlignToPixelEdge(canvas_->imageToClient(grip.pt), grip.bt, zoomFactor);
        const LONG dx = std::abs(clientPoint.x - center.x);
        const LONG dy = std::abs(clientPoint.y - center.y);
        if (dx <= gripWidth_ + 2 && dy <= gripHeight_ + 2) {
            const LONG distance = dx * dx + dy * dy;
            if (distance < closestDistance) {
                closestGrip = grip;
                closestDistance = distance;
            }
        }
    }
    return closestGrip;
}

void MovableElement::setSelected(bool selected) {
    isSelected_ = selected;
}

bool MovableElement::isSelected() const {
    return isSelected_;
}

ElementType MovableElement::getType() const {
    return ElementType::etUnknown;
}

CursorType MovableElement::GetCursorForBoundary(BoundaryType bt) {
    switch (bt) {
    case BoundaryType::btTopLeft:
    case BoundaryType::btBottomRight:
        return CursorType::ctResizeDiagonalMain;
    case BoundaryType::btTopRight:
    case BoundaryType::btBottomLeft:
        return CursorType::ctResizeDiagonalAnti;
    case BoundaryType::btTop:
    case BoundaryType::btBottom:
        return CursorType::ctResizeVertical;
    case BoundaryType::btLeft:
    case BoundaryType::btRight:
        return CursorType::ctResizeHorizontal;
    default:
        return CursorType::ctDefault;
    }
}

void MovableElement::setDrawDashedRectangle(bool draw) {
    drawDashedRectangle_ = draw;
}

int MovableElement::getX() {
    return getMinPoint(axisX)->x;
}

int MovableElement::getY() {
    return getMinPoint(axisY)->y;
}

RECT MovableElement::getPaintBoundingRect() {
    int radius = (std::max<int>)(penSize_, gripWidth_);
    radius += static_cast<int>(std::ceil(options_->get<float>(OptionId::BLUR)));
    RECT res = { getX() - radius, getY() - radius, getWidth() + radius * 2, getHeight() + radius * 2 };
    res.right += res.left;
    res.bottom += res.top;
    return res;
}

void MovableElement::setPos(int x, int y) {
    int width = getWidth();
    int height = getHeight();
    int canvasWidth = canvas_->getWidth();
    int canvasHeight = canvas_->getHeigth();

    if (x <= 0) {
        x = 0;
    } else if (x + width > canvasWidth) {
        x = canvasWidth - width;
    }
    if (y < 0) {
        y = 0;
    } else if (y + height > canvasHeight) {
        y = canvasHeight - height;
    }

    getMinPoint(axisX)->x = x;
    getMinPoint(axisY)->y = y;
    width = getWidth();
    height = getHeight();
    resize(width, height);
}

bool MovableElement::move(int offsetX, int offsetY, bool checkBounds) {
    int canvasWidth = canvas_->getWidth();
    int canvasHeight = canvas_->getHeigth();
    int x = getX();
    int y = getY();
    int right = x + getWidth();
    int bottom = y + getHeight();
    int newX = x + offsetX;
    int newY = y + offsetY;
    int newRight = right + offsetX;
    int newBottom = bottom + offsetY;

    if (checkBounds) {
        if ((newX < 0 || newX >= canvasWidth) && (newRight < 0 || newRight >= canvasWidth)) {
            offsetX = 0;
        }
        if ((newY < 0 || newY >= canvasHeight) && (newBottom < 0 || newBottom >= canvasHeight)) {
            offsetY = 0;
        }
    }

    if (offsetX == 0 && offsetY == 0) {
        return false;
    }
    startPoint_.x += offsetX;
    endPoint_.x += offsetX;
    startPoint_.y += offsetY;
    endPoint_.y += offsetY;
    return true;
}

bool MovableElement::isItemAtPos(int x, int y) {
    int elementX = getX();
    int elementY = getY();
    int elementWidth = getWidth();
    int elementHeight = getHeight();
    return (x + kSelectRadius >= elementX && x <= elementX + elementWidth + kSelectRadius && y + kSelectRadius >=
        elementY && y <= elementY + elementHeight + kSelectRadius);
}

void MovableElement::resize(int width, int height) {
    if (width < 1) {
        width = 1;
    }
    if (height < 1) {
        height = 1;
    }
    getMaxPoint(axisX)->x = width - 1 + getX();
    getMaxPoint(axisY)->y = height - 1 + getY();
}

void MovableElement::createGrips() {
    int x = getX();
    int y = getY();
    int width = getWidth() - 1;
    int height = getHeight() - 1;

    // item order is important!!!!
    POINT pts[8] = {
        { x + width, y + height }, { x + width / 2, y + height }, { x, y + height }, { x + width, y + height / 2 },
        { x, y + height / 2 }, { x, y }, { x + width / 2, y }, { x + width, y },
    };

    for (int i = 0; i < 8; i++) {
        int ptX = pts[i].x;
        int ptY = pts[i].y;
        Grip grip;
        grip.pt.x = ptX;
        grip.pt.y = ptY;
        if (ptX == startPoint_.x && ptY == startPoint_.y) {
            grip.gpt = GripPointType::gptStartPoint;
        } else if (ptX == endPoint_.x && ptY == endPoint_.y) {
            grip.gpt = GripPointType::gptEndPoint;
        }
        grip.bt = static_cast<BoundaryType>(i);
        grips_[i] = grip;
    }
}

void MovableElement::beginMove() {
    isMoving_ = true;
}

void MovableElement::endMove() {
    isMoving_ = false;
}

bool MovableElement::isMoving() const {
    return isMoving_;
}




bool MovableElement::isResizable() const {
    return true;
}

bool MovableElement::isEmpty() const {
    return false;
}

POINT* MovableElement::getMaxPoint(Axis axis) {
    if (axis == axisX) {
        return endPoint_.x > startPoint_.x ? &endPoint_ : &startPoint_;
    } else {
        return endPoint_.y > startPoint_.y ? &endPoint_ : &startPoint_;
    }
}

POINT* MovableElement::getMinPoint(Axis axis) {
    if (axis == axisX) {
        return startPoint_.x < endPoint_.x ? &startPoint_ : &endPoint_;
    } else {
        return startPoint_.y < endPoint_.y ? &startPoint_ : &endPoint_;
    }
}

void MovableElement::setDrawBorder(bool enable) {
    drawBorder_ = enable;
}

bool MovableElement::getDrawBorder() const {
    return drawBorder_;
}

}
