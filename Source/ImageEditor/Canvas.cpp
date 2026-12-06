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

#include "Canvas.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "3rdpart/GdiPlusH.h"
#include "Core/Logging.h"
#include "Core/i18n/Translator.h"
#include "Document.h"
#include "DrawingElement.h"
#include "DrawingTool.h"
#include "ImageEditor/Gui/InputBoxControl.h"
#include "InputBox.h"
#include "MovableElements.h"
#include "SpeechBalloon.h"

namespace ImageEditor {

namespace {

// COLORONCOLOR samples the source pixel at the center of each destination pixel.
LONG ZoomedToImagePixel(LONG position, LONG zoomedExtent, int imageExtent) {
    return static_cast<LONG>(std::floor((position + 0.5) * imageExtent / zoomedExtent));
}
}

Canvas::Canvas(HWND parent) {
    parentWindow_ = parent;
    callback_ = nullptr;
    drawingToolType_ = DrawingToolType::dtNone;
    previousDrawingTool_ = DrawingToolType::dtNone;
    //    buffer_               = NULL;
    currentCursor_ = CursorType::ctDefault;
    scrollOffset_.x = 0;
    scrollOffset_.y = 0;
    overlay_ = nullptr;
    showOverlay_ = false;
    zoomFactor_ = 1;
    foregroundColor_ = Gdiplus::Color(255, 0, 0);
    backgroundColor_ = Gdiplus::Color(255, 255, 255);
    textColor_ = Gdiplus::Color(255, 0, 0, 0);
    stepColorsSet_ = false;
    penSize_ = 12;
    originalPenSize_ = 0;
    roundingRadius_ = 12;
    originalRoundingRadius_ = 0;
    originalBlurRadius_ = 0;
    selection_ = nullptr;
    canvasChanged_ = true;
    fullRender_ = true;
    blurRadius_ = 1.0f;
    blurRectanglesCount_ = 0;
    currentDrawingTool_ = nullptr;
    isDocumentModified_ = false;
    memset(&font_, 0, sizeof(font_));
    doc_ = nullptr;
    canvasWidth_ = 1;
    canvasHeight_ = 1;
    nextNumber_ = 1;
    stepFontSize_ = kDefaultStepFontSize;
    stepInitialValue_ = 1;
    fillTextBackground_ = false;
    cropOnExport_ = true;
    invertSelection_ = false;
    arrowMode_ = Arrow::ArrowMode::Mode1;
    manipulationStarted_ = false;
    dpiX_ = 1.0f;
    dpiY_ = 1.0f;
    createDoubleBuffer();
}

Canvas::~Canvas() {
    delete currentDrawingTool_;
    delete overlay_;
    for (auto& i : elementsToDelete_) {
        delete i;
    }
}

void Canvas::setSize(int x, int y) {
    if (x < 1 || x > 10000) {
        x = 1;
    }
    if (y < 1 || y > 10000) {
        y = 1;
    }
    canvasWidth_ = x;
    canvasHeight_ = y;
    createDoubleBuffer();
}

Document* Canvas::currentDocument() const {
    return doc_;
}

void Canvas::setDocument(Document* doc) {
    doc_ = doc;
    updateView();
}

bool Canvas::handleMouseMessage(UINT message, WPARAM wParam, POINT clientPoint, POINT scrollOffset) {
    setScrollOffset(scrollOffset);
    mouseClientPoint_ = clientPoint;

    if (message == WM_MOUSEWHEEL) {
        if (!(GET_KEYSTATE_WPARAM(wParam) & MK_CONTROL)) {
            return false;
        }
        zoomWheelDelta_ += GET_WHEEL_DELTA_WPARAM(wParam);
        const int steps = zoomWheelDelta_ / WHEEL_DELTA;
        zoomWheelDelta_ %= WHEEL_DELTA;
        zoomBySteps(steps, clientPoint, scrollOffset);
        return true;
    }

    if (message == WM_MBUTTONDOWN || message == WM_MBUTTONDBLCLK) {
        if (!containsClientPoint(clientPoint)) {
            return false;
        }
        setZoomFactor(1.0f, clientPoint, scrollOffset);
        return true;
    }

    if (message == WM_CAPTURECHANGED) {
        mouseDown_ = false;
        textMouseCaptured_ = false;
        return true;
    }

    if (!currentDrawingTool_) {
        return false;
    }

    const bool insideCanvas = containsClientPoint(clientPoint);
    if (insideCanvas && currentDrawingTool_->handleClientMouseMessage(message, wParam, clientPoint, scrollOffset)) {
        return true;
    }

    const POINT point = clientToImage(clientPoint);
    switch (message) {
    case WM_MOUSEMOVE:
        if (textMouseCaptured_) {
            forwardTextMouse(message, wParam, point);
        } else if (mouseDown_ || insideCanvas) {
            if (mouseDown_ && (wParam & MK_LBUTTON)) {
                currentDrawingTool_->continueDraw(point.x, point.y, static_cast<DWORD>(wParam));
            }
            setCursor(currentDrawingTool_->getCursor(point.x, point.y));
        }
        break;

    case WM_LBUTTONDOWN:
        if (forwardTextMouse(message, wParam, point)) {
            if (HWND inputBox = getRichEditControl(); inputBox && ::GetFocus() != inputBox) {
                ::SetFocus(inputBox);
            }
            textMouseCaptured_ = true;
            ::SetCapture(parentWindow_);
        } else {
            if (::GetFocus() != parentWindow_) {
                ::SetFocus(parentWindow_);
            }
            if (insideCanvas) {
                mouseDown_ = true;
                ::SetCapture(parentWindow_);
                currentDrawingTool_->beginDraw(point.x, point.y);
            }
        }
        break;

    case WM_LBUTTONUP:
        if (textMouseCaptured_) {
            forwardTextMouse(message, wParam, point);
            textMouseCaptured_ = false;
            ::ReleaseCapture();
        } else if (mouseDown_) {
            currentDrawingTool_->endDraw(point.x, point.y);
            mouseDown_ = false;
            ::ReleaseCapture();
        }
        break;

    case WM_RBUTTONUP:
        if (!forwardTextMouse(message, wParam, point)) {
            currentDrawingTool_->rightButtonClick(point.x, point.y);
        }
        break;

    case WM_LBUTTONDBLCLK:
        if (!forwardTextMouse(message, wParam, point) && insideCanvas) {
            currentDrawingTool_->mouseDoubleClick(point.x, point.y);
        }
        break;
    }
    return true;
}

bool Canvas::isDrawing() const {
    return mouseDown_;
}

bool Canvas::containsClientPoint(POINT point) const {
    const SIZE size = getZoomedSize();
    const RECT imageRect = { -scrollOffset_.x, -scrollOffset_.y, size.cx - scrollOffset_.x, size.cy - scrollOffset_.y };
    return PtInRect(&imageRect, point);
}

POINT Canvas::clientToImage(POINT point) const {
    const SIZE size = getZoomedSize();
    return { ZoomedToImagePixel(point.x + scrollOffset_.x, size.cx, canvasWidth_),
             ZoomedToImagePixel(point.y + scrollOffset_.y, size.cy, canvasHeight_) };
}

RECT Canvas::getImageSelectionBounds(POINT zoomedStart, POINT zoomedEnd) const {
    const SIZE size = getZoomedSize();
    const auto getRange = [](LONG first, LONG last, LONG zoomedExtent, int imageExtent) {
        first = std::clamp(first, 0L, zoomedExtent - 1);
        last = std::clamp(last, 0L, zoomedExtent - 1);
        const auto [low, high] = std::minmax(first, last);
        // The outermost screen pixels also represent the edges of the image.
        const LONG left = low == 0 ? 0 : ZoomedToImagePixel(low, zoomedExtent, imageExtent);
        const LONG right
            = high == zoomedExtent - 1 ? imageExtent : ZoomedToImagePixel(high, zoomedExtent, imageExtent) + 1;
        return std::pair { left, right };
    };
    const auto [left, right] = getRange(zoomedStart.x, zoomedEnd.x, size.cx, canvasWidth_);
    const auto [top, bottom] = getRange(zoomedStart.y, zoomedEnd.y, size.cy, canvasHeight_);
    return { left, top, right, bottom };
}

POINT Canvas::imageToClient(POINT point) const {
    point = imageToZoomed(point);
    return { point.x - scrollOffset_.x, point.y - scrollOffset_.y };
}

POINT Canvas::imageToZoomed(POINT point) const {
    const SIZE size = getZoomedSize();
    return { static_cast<LONG>(std::floor(static_cast<double>(point.x) * size.cx / canvasWidth_)),
             static_cast<LONG>(std::floor(static_cast<double>(point.y) * size.cy / canvasHeight_)) };
}

TextElement* Canvas::activeTextElement() const {
    return getCurrentlyEditedTextElement();
}

bool Canvas::forwardTextMouse(UINT message, WPARAM wParam, POINT imagePoint) {
    auto* element = activeTextElement();
    if (!element) {
        return false;
    }

    const auto inputRect = element->getInputBoxRect();
    const int x = imagePoint.x - inputRect.X;
    const int y = imagePoint.y - inputRect.Y;
    if (!textMouseCaptured_ && !inputRect.Contains(imagePoint.x, imagePoint.y)) {
        return false;
    }

    element->getInputBox()->handleMessage(message, wParam, MAKELPARAM(x, y));
    return true;
}

void Canvas::render(HDC dc, const RECT& paintRect, POINT scrollOffset) {
    using namespace Gdiplus;
    setScrollOffset(scrollOffset);
    const SIZE size = getZoomedSize();
    const RECT imageRect = { -scrollOffset.x, -scrollOffset.y, size.cx - scrollOffset.x, size.cy - scrollOffset.y };
    RECT visibleRect;
    if (!doc_ || !IntersectRect(&visibleRect, &paintRect, &imageRect)) {
        return;
    }

    if (canvasChanged_ || fullRender_) {
        renderInBuffer(updatedRect_);
    }

    if (!blitBitmap(dc, visibleRect, scrollOffset)) {
        return;
    }
    if (zoomFactor_ == 1) {
        return;
    }

    Graphics graphics(dc);
    graphics.SetPageUnit(UnitPixel);
    graphics.SetClip(Rect(visibleRect.left, visibleRect.top, visibleRect.right - visibleRect.left,
                          visibleRect.bottom - visibleRect.top));
    // Only the positions of the controls are projected into zoomed coordinates.
    graphics.TranslateTransform(-static_cast<REAL>(scrollOffset.x), -static_cast<REAL>(scrollOffset.y));
    graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias8x8);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    //graphics.SetCompositingQuality(CompositingQualityHighQuality);
    renderOverlays(&graphics);
}

bool Canvas::blitBitmap(HDC dc, const RECT& visibleRect, POINT scrollOffset) const {
    using namespace Gdiplus;
    BitmapData bitmapData;
    const Rect lockRect(0, 0, getWidth(), getHeigth());
    if (buffer_->LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppARGB, &bitmapData) != Ok) {
        return false;
    }

    BITMAPINFO bitmapInfo { };
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;
    bitmapInfo.bmiHeader.biWidth = getWidth();
    bitmapInfo.bmiHeader.biHeight = -getHeigth();
    bitmapInfo.bmiHeader.biBitCount = 32;

    const auto* source = static_cast<const uint8_t*>(bitmapData.Scan0);
    if (zoomFactor_ == 1) {
        const int x = visibleRect.left + scrollOffset.x;
        const int y = visibleRect.top + scrollOffset.y;
        const int width = visibleRect.right - visibleRect.left;
        const int height = visibleRect.bottom - visibleRect.top;
        SetDIBitsToDevice(dc, visibleRect.left, visibleRect.top, width, height, x, y, y, height,
                          source + y * std::abs(bitmapData.Stride), &bitmapInfo, DIB_RGB_COLORS);
    } else if (zoomFactor_ > 1) {
        // Keep enlarged blocks aligned across partial repaints and scrolling.
        const int scale = static_cast<int>(zoomFactor_);
        const RECT sourceRect
            = { (visibleRect.left + scrollOffset.x) / scale, (visibleRect.top + scrollOffset.y) / scale,
                (visibleRect.right + scrollOffset.x + scale - 1) / scale,
                (visibleRect.bottom + scrollOffset.y + scale - 1) / scale };
        const int width = sourceRect.right - sourceRect.left;
        const int height = sourceRect.bottom - sourceRect.top;
        // StretchDIBits measures the source Y coordinate from the bottom of the bitmap.
        const int sourceY = getHeigth() - sourceRect.bottom;
        const int oldMode = SetStretchBltMode(dc, COLORONCOLOR);
        StretchDIBits(dc, sourceRect.left * scale - scrollOffset.x, sourceRect.top * scale - scrollOffset.y,
                      width * scale, height * scale, sourceRect.left, sourceY, width, height, source, &bitmapInfo,
                      DIB_RGB_COLORS, SRCCOPY);
        SetStretchBltMode(dc, oldMode);
    } else {
        const SIZE size = getZoomedSize();
        const int oldMode = SetStretchBltMode(dc, COLORONCOLOR);
        StretchDIBits(dc, -scrollOffset.x, -scrollOffset.y, size.cx, size.cy, 0, 0, getWidth(), getHeigth(), source,
                      &bitmapInfo, DIB_RGB_COLORS, SRCCOPY);
        SetStretchBltMode(dc, oldMode);
    }
    buffer_->UnlockBits(&bitmapData);

    return true;
}

void Canvas::renderOverlays(Painter* graphics) {
    if (overlay_ && showOverlay_) {
        overlay_->render(graphics);
    }
    for (auto* element : elementsOnCanvas_) {
        element->renderGrips(graphics);
    }
}

Gdiplus::Rect Canvas::currentRenderingRect() const {
    return currentRenderingRect_;
}

bool Canvas::isRoundingRectangleSelected() const {
    for (auto el : elementsOnCanvas_) {
        if (el->isSelected()
            && (el->getType() == ElementType::etRoundedRectangle
                || el->getType() == ElementType::etFilledRoundedRectangle)) {
            return true;
        }
    }
    return false;
}

bool Canvas::isDocumentModified() const {
    return isDocumentModified_;
}

void Canvas::setDocumentModified(bool modified) {
    isDocumentModified_ = modified;
    onDocumentModified();
}

void Canvas::setCallback(Callback* callback) {
    callback_ = callback;
}

void Canvas::setPenSize(int size) {
    if (size < 1 || size > kMaxPenSize) {
        return;
    }
    penSize_ = size;
    if (currentDrawingTool_) {
        currentDrawingTool_->setPenSize(size);
    }
    for (auto& el : elementsOnCanvas_) {
        if (el->isSelected() && el->isPenSizeUsed()) {
            RECT paintRect = el->getPaintBoundingRect();
            el->setPenSize(size);
            RECT newPaintRect = el->getPaintBoundingRect();
            UnionRect(&paintRect, &paintRect, &newPaintRect);
            updateView(paintRect);
        }
    }
}

int Canvas::getPenSize() const {
    return penSize_;
}

void Canvas::beginPenSizeChanging() {
    if (!originalPenSize_) {
        originalPenSize_ = penSize_;
    }
}

void Canvas::endPenSizeChanging(int penSize) {
    penSize_ = penSize;
    if (originalPenSize_ == 0 || originalPenSize_ == penSize_) {
        return;
    }
    int updatedElementsCount = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitPenSizeChanged;
    for (auto& element : elementsOnCanvas_) {
        if (element->isSelected()) {
            UndoHistoryItemElement uhie;
            uhie.penSize = originalPenSize_;
            RECT paintRect = element->getPaintBoundingRect();
            uhie.movableElement = element;
            element->setPenSize(penSize);
            RECT newPaintRect = element->getPaintBoundingRect();
            uhi->elements.push_back(uhie);
            UnionRect(&paintRect, &paintRect, &newPaintRect);
            updatedElementsCount++;
            updateView(paintRect);
        }
    }
    if (updatedElementsCount) {
        addUndoHistoryItem(std::move(uhi));
    }
    originalPenSize_ = 0;
}

void Canvas::setRoundingRadius(int radius) {
    if (radius < 1 || radius > kMaxRoundingRadius) {
        return;
    }

    roundingRadius_ = radius;
    if (currentDrawingTool_) {
        currentDrawingTool_->setRoundingRadius(radius);
    }
    for (const auto& el : elementsOnCanvas_) {
        if (el->isSelected() && el->isPenSizeUsed()) {
            RECT paintRect = el->getPaintBoundingRect();
            el->setRoundingRadius(radius);
            RECT newPaintRect = el->getPaintBoundingRect();
            UnionRect(&paintRect, &paintRect, &newPaintRect);
            updateView(paintRect);
        }
    }
}

int Canvas::getRoundingRadius() const {
    return roundingRadius_;
}

void Canvas::beginRoundingRadiusChanging() {
    if (!originalRoundingRadius_) {
        originalRoundingRadius_ = roundingRadius_;
    }
}

void Canvas::endRoundingRadiusChanging(int radius) {
    roundingRadius_ = radius;
    if (originalRoundingRadius_ == 0 || originalRoundingRadius_ == roundingRadius_) {
        return;
    }
    int updatedElementsCount = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitRoundingRadiusChanged;
    for (auto* element : elementsOnCanvas_) {
        if (element->isSelected()
            && (element->getType() == ElementType::etRoundedRectangle
                || element->getType() == ElementType::etFilledRoundedRectangle)) {
            UndoHistoryItemElement uhie;
            uhie.penSize = originalRoundingRadius_;
            RECT paintRect = element->getPaintBoundingRect();
            uhie.movableElement = element;
            element->setRoundingRadius(radius);
            RECT newPaintRect = element->getPaintBoundingRect();
            uhi->elements.push_back(uhie);
            UnionRect(&paintRect, &paintRect, &newPaintRect);
            updatedElementsCount++;
            updateView(paintRect);
        }
    }
    if (updatedElementsCount) {
        addUndoHistoryItem(std::move(uhi));
    }
    originalRoundingRadius_ = 0;
}

void Canvas::setForegroundColor(Gdiplus::Color color) {
    if (drawingToolType_ == DrawingToolType::dtStepNumber) {
        stepForegroundColor_ = color;
    } else {
        foregroundColor_ = color;
    }
    if (currentDrawingTool_) {
        currentDrawingTool_->setForegroundColor(color);
    }
    int updatedElementsCount = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitElementForegroundColorChanged;
    for (size_t i = 0; i < elementsOnCanvas_.size(); i++) {
        MovableElement* element = elementsOnCanvas_[i];
        if (element->isSelected() && element->isColorUsed()) {
            UndoHistoryItemElement uhie;
            uhie.color = element->getColor();
            uhie.pos = i;
            uhie.movableElement = element;
            element->setColor(color);
            if (!IsTextElementType(element->getType())) {
                // TextElements saves it's color by itself
                uhi->elements.push_back(std::move(uhie));
                updatedElementsCount++;
            }
        }
    }
    if (updatedElementsCount) {
        addUndoHistoryItem(std::move(uhi));
        updateView();
    }
}

void Canvas::setBackgroundColor(Gdiplus::Color color) {
    if (drawingToolType_ == DrawingToolType::dtStepNumber) {
        stepBackgroundColor_ = color;
    } else {
        backgroundColor_ = color;
    }

    if (currentDrawingTool_) {
        currentDrawingTool_->setBackgroundColor(color);
    }
    size_t updatedElementsCount = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitElementBackgroundColorChanged;
    for (size_t i = 0; i < elementsOnCanvas_.size(); i++) {
        MovableElement* element = elementsOnCanvas_[i];
        if (element->isSelected() && element->isBackgroundColorUsed()) {
            UndoHistoryItemElement uhie;
            uhie.color = element->getBackgroundColor();
            uhie.pos = i;
            uhie.movableElement = element;
            element->setBackgroundColor(color);
            uhi->elements.push_back(uhie);
            updatedElementsCount++;
        }
    }
    if (updatedElementsCount) {
        addUndoHistoryItem(std::move(uhi));
        updateView();
    }
}

Gdiplus::Color Canvas::getForegroundColor() const {
    return foregroundColor_;
}

Gdiplus::Color Canvas::getBackgroundColor() const {
    return backgroundColor_;
}

void Canvas::setTextColor(Gdiplus::Color color) {
    textColor_ = color;
    for (auto* element : elementsOnCanvas_) {
        if (element->isSelected() && IsTextElementType(element->getType())) {
            if (auto* textElement = dynamic_cast<TextElement*>(element)) {
                textElement->setTextColor(color);
            }
        }
    }
    onTextColorChanged(color);
    updateView();
}

Gdiplus::Color Canvas::getTextColor() const {
    return textColor_;
}

Gdiplus::Color Canvas::getStepForegroundColor() const {
    return stepForegroundColor_;
}

Gdiplus::Color Canvas::getStepBackgroundColor() const {
    return stepBackgroundColor_;
}

void Canvas::setStepColors(Gdiplus::Color fgColor, Gdiplus::Color bgColor) {
    stepForegroundColor_ = fgColor;
    stepBackgroundColor_ = bgColor;
    stepColorsSet_ = true;
}

bool Canvas::isStepColorSet() const {
    return stepColorsSet_;
}

void Canvas::setFont(LOGFONT font, DWORD changeMask) {
    font_ = font;
    /*if ( currentDrawingTool_ ) {
        currentDrawingTool_->setForegroundColor(color);
    }*/
    /*    UndoHistoryItem uhi;
        uhi.type = uitFontChanged;*/
    for (auto& element : elementsOnCanvas_) {
        if (element->isSelected() && IsTextElementType(element->getType())) {
            /*UndoHistoryItemElement uhie;
            uhie.color = elementsOnCanvas_[i]->getColor();
            uhie.pos = i;
            uhie.movableElement = elementsOnCanvas_[i];*/
            auto textItem = dynamic_cast<TextElement*>(element);
            if (textItem) {
                textItem->setFont(font, changeMask);
            }

            /*uhi.elements.push_back(uhie);
            updatedElementsCount++;*/
        }
    }
    /*if ( updatedElementsCount ) {
        addUndoHistoryItem(uhi);
        updateView();
    }*/
}

void Canvas::setTextAlignment(WORD alignment) {
    for (auto& element : elementsOnCanvas_) {
        if (element->isSelected() && IsTextElementType(element->getType())) {
            if (auto* textItem = dynamic_cast<TextElement*>(element)) {
                textItem->setTextAlignment(alignment);
            }
        }
    }
    updateView();
}

LOGFONT Canvas::getFont() const {
    return font_;
}

AbstractDrawingTool* Canvas::setDrawingToolType(DrawingToolType toolType, bool notify) {
    if (drawingToolType_ == toolType) {
        return currentDrawingTool_;
    }
    previousDrawingTool_ = drawingToolType_;
    drawingToolType_ = toolType;
    if (previousDrawingTool_ == DrawingToolType::ZOOM) {
        setCursor(CursorType::ctDefault);
    }
    if (toolType != DrawingToolType::dtColorPicker) {
        unselectAllElements();
    }

    // showOverlay(toolType == dtCrop );

    delete currentDrawingTool_;
    currentDrawingTool_ = nullptr;
    if (toolType == DrawingToolType::dtPen) {
        currentDrawingTool_ = new PenTool(this);
    } else if (toolType == DrawingToolType::dtBrush) {
        currentDrawingTool_ = new BrushTool(this);
    } else if (toolType == DrawingToolType::dtMarker) {
        currentDrawingTool_ = new MarkerTool(this);
    } else if (toolType == DrawingToolType::dtBlur) {
#if GDIPVER >= 0x0110
        currentDrawingTool_ = new BlurTool(this);
#else
        LOG(ERROR) << "Blur effect is not supported by current version of GdiPlus.";
#endif
    } else if (toolType == DrawingToolType::dtColorPicker) {
        currentDrawingTool_ = new ColorPickerTool(this);
    } else if (toolType == DrawingToolType::ZOOM) {
        currentDrawingTool_ = new ZoomTool(this);
        setCursor(CursorType::ZOOM_IN);
    } else if (toolType == DrawingToolType::dtText) {
        currentDrawingTool_ = new TextTool(this);
    } else if (toolType == DrawingToolType::dtSpeechBalloon) {
        currentDrawingTool_ = new TextTool(this, ElementType::etSpeechBalloon);
    } else if (toolType == DrawingToolType::dtCrop) {
        currentDrawingTool_ = new CropTool(this);
        showOverlay(true);
    } else {
        ElementType type;
        bool createVectorTool = true;
        if (toolType == DrawingToolType::dtLine) {
            type = ElementType::etLine;
        } else if (toolType == DrawingToolType::dtArrow) {
            type = ElementType::etArrow;
        } else if (toolType == DrawingToolType::dtRectangle) {
            type = ElementType::etRectangle;
        } else if (toolType == DrawingToolType::dtBlurringRectangle) {
            type = ElementType::etBlurringRectangle;
        } else if (toolType == DrawingToolType::dtPixelateRectangle) {
            type = ElementType::etPixelateRectangle;
        } else if (toolType == DrawingToolType::dtFilledRectangle) {
            type = ElementType::etFilledRectangle;
        } else if (toolType == DrawingToolType::dtRoundedRectangle) {
            type = ElementType::etRoundedRectangle;
        } else if (toolType == DrawingToolType::dtEllipse) {
            type = ElementType::etEllipse;
        } else if (toolType == DrawingToolType::dtFilledRoundedRectangle) {
            type = ElementType::etFilledRoundedRectangle;
        } else if (toolType == DrawingToolType::dtFilledEllipse) {
            type = ElementType::etFilledEllipse;
        } else if (toolType == DrawingToolType::dtStepNumber) {
            type = ElementType::etStepNumber;
        } else if (toolType == DrawingToolType::dtMove) {
            currentDrawingTool_ = new MoveAndResizeTool(this, ElementType::etNone);
            createVectorTool = false;
            /*updateView();
            return currentDrawingTool_;*/
        } else if (toolType == DrawingToolType::dtSelection) {
            currentDrawingTool_ = new SelectionTool(this);
            createVectorTool = false;
            /*updateView();
            return currentDrawingTool_;*/
        } else {
            LOG(ERROR) << "createElement for toolType=" << static_cast<int>(toolType) << " not implemented.";
            return nullptr;
        }

        if (createVectorTool) {
            currentDrawingTool_ = new VectorElementTool(this, type);
        }

        // currentDrawingTool_ = new VectorElementTool( this, type );
    }
    Gdiplus::Color fgColor = foregroundColor_;
    Gdiplus::Color bgColor = backgroundColor_;

    if (toolType == DrawingToolType::dtStepNumber) {
        if (stepColorsSet_) {
            fgColor = stepForegroundColor_;
            bgColor = stepBackgroundColor_;

            onForegroundColorChanged(fgColor);
            onBackgroundColorChanged(bgColor);
        }
    } else if (previousDrawingTool_ == DrawingToolType::dtStepNumber) {
        onForegroundColorChanged(fgColor);
        onBackgroundColorChanged(bgColor);
    }

    currentDrawingTool_->setPenSize(penSize_);
    currentDrawingTool_->setRoundingRadius(roundingRadius_);
    currentDrawingTool_->setForegroundColor(fgColor);
    currentDrawingTool_->setBackgroundColor(bgColor);
    if (notify) {
        onDrawingToolChanged(toolType);
    }

    updateView();
    return currentDrawingTool_;
}

void Canvas::setPreviousDrawingTool() {
    if (previousDrawingTool_ != DrawingToolType::dtNone) {
        setDrawingToolType(previousDrawingTool_, true);
    }
}

AbstractDrawingTool* Canvas::getCurrentDrawingTool() const {
    return currentDrawingTool_;
}

void Canvas::addMovableElement(MovableElement* element) {
    if (element->getType() == ElementType::etSelection) {
        delete selection_;
        selection_ = element;
        return;
    }

    auto it = std::find(elementsOnCanvas_.begin(), elementsOnCanvas_.end(), element);

    if (it == elementsOnCanvas_.end()) {
        elementsOnCanvas_.push_back(element);
        if (element->getType() == ElementType::etBlurringRectangle
            || element->getType() == ElementType::etPixelateRectangle) {
            blurRectanglesCount_++;
        }
        if (element->getType() != ElementType::etCrop) {
            auto historyItem = std::make_unique<UndoHistoryItem>();
            historyItem->type = UndoHistoryItemType::uitElementAdded;
            UndoHistoryItemElement uhie;
            uhie.pos = elementsOnCanvas_.size();
            uhie.movableElement = element;
            historyItem->elements.push_back(uhie);
            addUndoHistoryItem(std::move(historyItem));
            setDocumentModified(true);
        }

        elementsToDelete_.push_back(element);
    }
}

bool Canvas::addDrawingElementToDoc(DrawingElement* element) {
    currentDocument()->addDrawingElement(element);
    return true;
}

void Canvas::beginDocDrawing() {
    beginManipulation();
    currentDocument()->beginDrawing();
}

void Canvas::endDocDrawing() {
    currentDocument()->endDrawing();
    auto historyItem = std::make_unique<UndoHistoryItem>();
    historyItem->type = UndoHistoryItemType::uitDocumentChanged;
    addUndoHistoryItem(std::move(historyItem));
}

void Canvas::beginManipulation() {
    manipulationStarted_ = true;
}

void Canvas::endManipulation() {
    manipulationStarted_ = false;
}

bool Canvas::manipulationStarted() const {
    return manipulationStarted_;
}

int Canvas::deleteSelectedElements() {
    int deletedCount = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitElementRemoved;
    bool isStepNumberRemoved = false;

    for (auto it = elementsOnCanvas_.begin(); it != elementsOnCanvas_.end();) {
        if ((*it)->isSelected() && (*it)->getType() != ElementType::etCrop) {
            (*it)->setSelected(false);
            UndoHistoryItemElement uhie;
            uhie.movableElement = *it;
            uhie.pos = std::distance(elementsOnCanvas_.begin(), it);
            uhi->elements.push_back(uhie);
            it = elementsOnCanvas_.erase(it);
            if (uhie.movableElement->getType() == ElementType::etStepNumber) {
                isStepNumberRemoved = true;
            }
            deletedCount++;
        } else {
            ++it;
        }
    }
    if (deletedCount) {
        addUndoHistoryItem(std::move(uhi));
        if (isStepNumberRemoved) {
            recalcStepNumbers();
        }
        updateView();
        selectionChanged();
    }
    return deletedCount;
}

float Canvas::getBlurRadius() const {
    return blurRadius_;
}

void Canvas::setBlurRadius(float radius) {
    blurRadius_ = radius;
}

void Canvas::beginBlurRadiusChanging() {
    if (originalBlurRadius_ == 0) {
        originalBlurRadius_ = blurRadius_;
    }
}

void Canvas::endBlurRadiusChanging(float radius) {
    blurRadius_ = radius;
    if (fabs(originalBlurRadius_) < 0.0001 || fabs(originalBlurRadius_ - blurRadius_) < 0.0001) {
        return;
    }
    int updatedElementsCount = 0;
    auto uhi = std::make_unique<Canvas::UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitBlurRadiusChanged;
    for (auto& element : elementsOnCanvas_) {
        if (element->isSelected()
            && (element->getType() == ElementType::etBlurringRectangle
                || element->getType() == ElementType::etPixelateRectangle)) {
            auto el = dynamic_cast<BlurringRectangle*>(element);
            if (el) {
                UndoHistoryItemElement uhie;
                uhie.floatVal = originalBlurRadius_;
                RECT paintRect = element->getPaintBoundingRect();
                uhie.movableElement = element;
                el->setBlurRadius(radius);
                RECT newPaintRect = element->getPaintBoundingRect();
                uhi->elements.push_back(uhie);
                UnionRect(&paintRect, &paintRect, &newPaintRect);
                updatedElementsCount++;
                updateView(paintRect);
            }
        }
    }
    if (updatedElementsCount) {
        addUndoHistoryItem(std::move(uhi));
    }
    originalBlurRadius_ = 0;
}

bool Canvas::hasBlurRectangles() const {
    return blurRectanglesCount_ != 0;
}

void Canvas::showOverlay(bool show) {
    if (show && !overlay_) {
        overlay_ = new CropOverlay(this, 0, 0, getWidth(), getHeigth());
    }
    showOverlay_ = show;
    updateView();
}

void Canvas::selectionChanged() {
    onSelectionChanged();
}

void Canvas::deleteMovableElement(MovableElement* element) {
    if (inputBoxOwner_ && element == inputBoxOwner_) {
        inputBoxOwner_->setSelected(false);
    }
    for (size_t i = 0; i < elementsOnCanvas_.size(); i++) {
        if (elementsOnCanvas_[i] == element) {
            elementsOnCanvas_.erase(elementsOnCanvas_.begin() + i);
            if (element->getType() == ElementType::etBlurringRectangle
                || element->getType() == ElementType::etPixelateRectangle) {
                blurRectanglesCount_--;
            }
            if (element->getType() == ElementType::etCrop && (drawingToolType_ != DrawingToolType::dtCrop)) {
                showOverlay(false);
            }
            if (element->getType() == ElementType::etStepNumber) {
                recalcStepNumbers();
            }
            // delete element;
            break;
        }
    }
}

void Canvas::cancelAddingMovableElement(MovableElement* element) {
    std::stack<std::unique_ptr<UndoHistoryItem>> preservedItems;

    while (!undoHistory_.empty()) {
        auto item = std::move(undoHistory_.top());
        undoHistory_.pop();

        const bool referencesElement = std::any_of(item->elements.begin(), item->elements.end(),
                                                   [element](const UndoHistoryItemElement& historyElement) {
                                                       return historyElement.movableElement == element;
                                                   });

        if (referencesElement) {
            if (item->type == UndoHistoryItemType::uitElementAdded) {
                break;
            }
        } else {
            preservedItems.push(std::move(item));
        }
    }

    while (!preservedItems.empty()) {
        undoHistory_.push(std::move(preservedItems.top()));
        preservedItems.pop();
    }

    deleteMovableElement(element);
}

void Canvas::updateView() {
    fullRender_ = true;
    RECT rc = { 0, 0, getWidth(), getHeigth() };
    updateView(rc);
}

/*
void Canvas::updateView( const CRgn& region ) {
    canvasChanged_ = true;
    if ( callback_ ) {
        callback_->updateView( this, region );
    }
}*/

void Canvas::updateView(RECT boundingRect) {
    using namespace Gdiplus;

    Rect newRect(boundingRect.left, boundingRect.top, boundingRect.right - boundingRect.left,
                 boundingRect.bottom - boundingRect.top);
    if (!newRect.Intersect(Rect(0, 0, canvasWidth_, canvasHeight_))) {
        return;
    }
    canvasChanged_ = true;

    if (updatedRect_.IsEmptyArea()) {
        updatedRect_ = newRect;
    } else {
        Rect::Union(updatedRect_, newRect, updatedRect_);
    }

    if (callback_) {
        callback_->updateView(this, updatedRect_, fullRender_ || hasBlurRectangles());
    }
}

void Canvas::setScrollOffset(POINT offset) {
    scrollOffset_ = offset;
}

void Canvas::createDoubleBuffer() {
    bufferedGr_.reset();
    fullRender_ = true;
    buffer_ = std::make_shared<Gdiplus::Bitmap>(canvasWidth_, canvasHeight_, PixelFormat32bppARGB);
    bufferedGr_ = std::make_unique<Gdiplus::Graphics>(buffer_.get());
    bufferedGr_->Clear(Gdiplus::Color::Transparent);
}

void Canvas::setCursor(CursorType cursorType) {
    if (currentCursor_ == cursorType) {
        return;
    }

    currentCursor_ = cursorType;
}

void Canvas::renderInBuffer(Gdiplus::Rect rc, bool forExport, bool includeOverlays) {
    using namespace Gdiplus;
    if (buffer_.use_count() > 1) {
        // An exported bitmap can outlive the next preview repaint.
        createDoubleBuffer();
    }
    const bool overlaysInBuffer = !forExport && includeOverlays && zoomFactor_ == 1;
    if (overlaysInBuffer && hasBlurRectangles()) {
        // Blur and pixelation sample neighboring pixels from the same buffer.
        fullRender_ = true;
    }
    if (fullRender_) {
        rc = Rect(0, 0, getWidth(), getHeigth());
    } else if (!forExport && hasBlurRectangles()) {
        // Keep the text layers available when blur and pixelation sample the canvas buffer.
        for (auto* element : elementsOnCanvas_) {
            if (!IsTextElementType(element->getType())) {
                continue;
            }

            const RECT paintRect = element->getPaintBoundingRect();
            const Rect textRect(paintRect.left, paintRect.top, paintRect.right - paintRect.left,
                                paintRect.bottom - paintRect.top);
            Rect::Union(rc, rc, textRect);
        }
        rc.Intersect(Rect(0, 0, getWidth(), getHeigth()));
    }
    currentRenderingRect_ = rc;
    Gdiplus::Region reg(rc);

    if (!fullRender_ && !forExport) {

        bufferedGr_->SetClip(&reg);
    } else {
        bufferedGr_->ResetClip();
    }
    // LOG(INFO) << "renderInBuffer " << rc.X << " " << rc.Y << " " << rc.Width << " " <<rc.Height << " forExport=" <<
    // forExport;
    bufferedGr_->SetPageUnit(Gdiplus::UnitPixel);
    bufferedGr_->SetSmoothingMode(SmoothingModeAntiAlias);

    if (!forExport) {
        // The document may contain transparent pixels even when its sampled
        // transparency flag is false. Clear previous element pixels before
        // compositing the document into the affected area again.
        SolidBrush whiteBrush(Color(255, 255, 255));
        bufferedGr_->FillRectangle(&whiteBrush, rc);
        /*int kSquareSize = 40;
        SolidBrush dark(Color(50,50,50));
        SolidBrush light(Color(100,100,100));
        int startX = rc.X - rc.X % kSquareSize;
        int startY = rc.Y - rc.Y % kSquareSize;
        int xCount = ceil(float(rc.Width) / kSquareSize)+1;
        int yCount = ceil(float(rc.Height) / kSquareSize)+1;
        bool isDark =  !(rc.Y / kSquareSize)%2 ;
        isDark =  (rc.X / kSquareSize)%2 == ( isDark ? 0 : 1);
        for (int j = 0; j < yCount; j++) {
            for (int i = 0; i < xCount; i++)
            {
                bufferedGr_->FillRectangle(isDark ? &dark : &light, startX + i * kSquareSize, startY + j * kSquareSize,
        kSquareSize, kSquareSize); isDark = !isDark;
            }
            isDark = !isDark;
        }*/
    } else {
        bufferedGr_->Clear(Color::Transparent);
    }

    doc_->render(bufferedGr_.get(), rc);

    if (currentDrawingTool_ != nullptr) {
        currentDrawingTool_->render(bufferedGr_.get());
    }

    /*if ( !fullRender_ ) {
            for ( int i=0; i< elementsOnCanvas_.size(); i++) {
                if ( elementsOnCanvas_[i]->getType() != etBlurringRectangle ) {
                    continue;
                }
                RECT paintRect = elementsOnCanvas_[i]->getPaintBoundingRect();
                RECT intersection;
                IntersectRect(&intersection, &paintRect, &rect);
                if ( !(intersection.left == 0 && intersection.right ==0 && intersection.top == 0 && intersection.bottom
       == 0) ) { UnionRect(&rect, &rect, &paintRect);
                }
            }
        }*/

    const RECT dirtyRect = { rc.X, rc.Y, rc.GetRight(), rc.GetBottom() };
    for (auto* element : elementsOnCanvas_) {
        const RECT paintRect = element->getPaintBoundingRect();
        RECT intersection;
        if (!fullRender_ && !IntersectRect(&intersection, &paintRect, &dirtyRect)) {
            continue;
        }

        auto* textElement = IsTextElementType(element->getType()) ? static_cast<TextElement*>(element) : nullptr;
        if (textElement && textElement->hasRenderableText()) {
            bufferedGr_->Flush();
            bufferedGr_.reset();
            textElement->prepareBackground(buffer_.get());
            bufferedGr_ = std::make_unique<Gdiplus::Graphics>(buffer_.get());
            bufferedGr_->SetPageUnit(Gdiplus::UnitPixel);
            bufferedGr_->SetSmoothingMode(SmoothingModeAntiAlias);
            if (!fullRender_ && !forExport) {
                bufferedGr_->SetClip(&reg);
            }
        }
        element->render(bufferedGr_.get());
    }

    if (overlaysInBuffer) {
        bufferedGr_->SetClip(rc);
        renderOverlays(bufferedGr_.get());
    }

    canvasChanged_ = false;
    fullRender_ = forExport;
    updatedRect_ = Rect();
}

void Canvas::getElementsByType(ElementType elementType, std::vector<MovableElement*>& out) const {
    for (auto element : elementsOnCanvas_) {
        if (elementType == ElementType::etNone || element->getType() == elementType) {
            out.push_back(element);
        }
    }
}

void Canvas::zoomBySteps(int steps, POINT anchor, POINT scrollOffset) {
    if (!steps) {
        return;
    }
    // Whole-number magnification gives every image pixel a square block of screen pixels.
    constexpr std::array ZOOM_LEVELS
        = { 0.125f, 0.25f, 0.5f, 0.75f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 10.0f, 12.0f, 14.0f, 16.0f };
    const int current
        = static_cast<int>(std::lower_bound(ZOOM_LEVELS.begin(), ZOOM_LEVELS.end(), zoomFactor_) - ZOOM_LEVELS.begin());
    const int next = std::clamp(current + steps, 0, static_cast<int>(ZOOM_LEVELS.size()) - 1);
    setZoomFactor(ZOOM_LEVELS[next], anchor, scrollOffset);
}

void Canvas::setZoomFactor(float zoomFactor, POINT anchor, POINT scrollOffset) {
    if (zoomFactor == zoomFactor_ || isDrawing() || textMouseCaptured_ || !doc_) {
        return;
    }

    const SIZE oldSize = getZoomedSize();
    if (zoomFactor_ == 1 || zoomFactor == 1) {
        fullRender_ = true;
    }
    zoomFactor_ = zoomFactor;
    const SIZE newSize = getZoomedSize();
    const auto getNewOffset = [](LONG anchor, LONG offset, LONG oldExtent, LONG newExtent, int imageExtent) {
        const LONG oldPosition = std::clamp(anchor + offset, 0L, oldExtent - 1);
        const LONG imagePixel = ZoomedToImagePixel(oldPosition, oldExtent, imageExtent);
        const double projectedPosition = (oldPosition + 0.5) * newExtent / oldExtent - 0.5;
        const LONG nearest = std::clamp(std::lround(projectedPosition), 0L, newExtent - 1);

        // Keep rounding inside the same source pixel whenever the new zoom can represent it.
        const LONG first
            = static_cast<LONG>(std::ceil(static_cast<double>(imagePixel) * newExtent / imageExtent - 0.5));
        const LONG pastLast
            = static_cast<LONG>(std::ceil(static_cast<double>(imagePixel + 1) * newExtent / imageExtent - 0.5));
        const LONG position = first < pastLast ? std::clamp(nearest, first, pastLast - 1) : nearest;
        return position - anchor;
    };

    if (callback_) {
        const POINT offset = { getNewOffset(anchor.x, scrollOffset.x, oldSize.cx, newSize.cx, canvasWidth_),
                               getNewOffset(anchor.y, scrollOffset.y, oldSize.cy, newSize.cy, canvasHeight_) };
        setScrollOffset(callback_->canvasZoomChanged(offset));
    }
    if (showOverlay_ && hasElementOfType(ElementType::etCrop)) {
        const auto crop = lastCrop();
        onCropChanged(crop.X, crop.Y, crop.Width, crop.Height);
    }
}

Gdiplus::Bitmap* Canvas::getBufferBitmap() const {
    return buffer_.get();
}

void Canvas::addUndoHistoryItem(std::unique_ptr<UndoHistoryItem> item) {
    undoHistory_.push(std::move(item));
    setDocumentModified(true);
}

bool Canvas::sampleImageColor(POINT imagePoint, Gdiplus::Color& color) {
    if (!doc_ || imagePoint.x < 0 || imagePoint.x >= canvasWidth_ || imagePoint.y < 0
        || imagePoint.y >= canvasHeight_) {
        return false;
    }

    fullRender_ = true;
    renderInBuffer(Gdiplus::Rect(0, 0, canvasWidth_, canvasHeight_), false, false);
    // At 100%, grips and guides are cached in the same buffer as the image.
    fullRender_ = zoomFactor_ == 1;
    return buffer_->GetPixel(imagePoint.x, imagePoint.y, &color) == Gdiplus::Ok;
}

std::shared_ptr<Gdiplus::Bitmap> Canvas::getBitmapForExport() {
    if (inputBoxOwner_) {
        unselectAllElements();
    }
    using namespace Gdiplus;
    Rect rc(0, 0, getWidth(), getHeigth());
    fullRender_ = true;
    renderInBuffer(rc, true);
    Crop* crop = nullptr;

    if (cropOnExport_) {
        // Find first Crop element
        for (auto& element : elementsOnCanvas_) {
            if (element->getType() == ElementType::etCrop) {
                crop = dynamic_cast<Crop*>(element);
                break;
            }
        }
    }

    if (!crop) {
        return buffer_;
    }

    int cropX = crop->getX();
    int cropY = crop->getY();
    int cropWidth = crop->getWidth();
    int cropHeight = crop->getHeight();

    auto bm = std::make_shared<Bitmap>(cropWidth, cropHeight);
    Graphics gr(bm.get());
    gr.DrawImage(buffer_.get(), 0, 0, cropX, cropY, cropWidth, cropHeight, UnitPixel);
    lastAppliedCrop_ = Rect(cropX, cropY, cropWidth, cropHeight);
    return bm;
}

SIZE Canvas::getExportBitmapSize() const {
    Crop* crop = nullptr;
    if (cropOnExport_) {
        // Find first Crop element
        for (auto element : elementsOnCanvas_) {
            if (element->getType() == ElementType::etCrop) {
                crop = dynamic_cast<Crop*>(element);
                break;
            }
        }
    }
    if (!crop) {
        return { static_cast<LONG>(buffer_->GetWidth()), static_cast<LONG>(buffer_->GetHeight()) };
    }


    return { crop->getWidth(), crop->getHeight() };
}

float Canvas::getZoomFactor() const {
    return zoomFactor_;
}

SIZE Canvas::getZoomedSize() const {
    return { static_cast<LONG>(std::ceil(canvasWidth_ * zoomFactor_)),
             static_cast<LONG>(std::ceil(canvasHeight_ * zoomFactor_)) };
}

MovableElement* Canvas::getElementAtPosition(int x, int y, ElementType et) {
    for (auto it = elementsOnCanvas_.rbegin(); it != elementsOnCanvas_.rend(); ++it) {
        MovableElement* element = *it;
        if (element->getType() != ElementType::etCrop && (et == ElementType::etNone || et == element->getType())) {
            if (element->isItemAtPos(x, y)) {
                return element;
            }
        }
    }

    for (auto it = elementsOnCanvas_.rbegin(); it != elementsOnCanvas_.rend(); ++it) {
        MovableElement* element = *it;
        if (element->getType() == ElementType::etCrop) {
            int elementX = element->getX();
            int elementY = element->getY();
            int elementWidth = element->getWidth();
            int elementHeight = element->getHeight();
            if (x >= elementX && x <= elementX + elementWidth && y >= elementY && y <= elementY + elementHeight) {
                return element;
            }
        }
    }

    return nullptr;
}

int Canvas::deleteElementsByType(ElementType elementType) {
    int count = 0;
    for (size_t i = 0; i < elementsOnCanvas_.size(); i++) {
        if (elementsOnCanvas_[i]->getType() == elementType) {
            if (elementsOnCanvas_[i] == inputBoxOwner_) {
                inputBoxOwner_->setSelected(false);
            }
            elementsOnCanvas_.erase(elementsOnCanvas_.begin() + i);
            i--;
            count++;
        }
    }
    if (count) {
        selectionChanged();
    }
    return count;
}

void Canvas::deleteAllElements() {
    if (inputBoxOwner_) {
        inputBoxOwner_->setSelected(false);
    }
    for (const auto& it : elementsOnCanvas_) {
        delete it;
    }
    elementsOnCanvas_.clear();
}

int Canvas::getWidth() const {
    return canvasWidth_;
}

int Canvas::getHeigth() const {
    return canvasHeight_;
}

CursorType Canvas::getCursor() const {
    return currentCursor_;
}

bool Canvas::undo() {
    if (inputBoxOwner_) {
        inputBoxOwner_->setSelected(false);
    }

    if (undoHistory_.empty()) {
        return false;
    }
    bool result = false;
    auto& item = undoHistory_.top();

    result = undoItem(*item);

    if (result) {
        undoHistory_.pop();
        setDocumentModified(true);
    }
    updateView();
    return result;
}

bool Canvas::undoItem(UndoHistoryItem& item) {
    bool result = false;
    if (item.type == UndoHistoryItemType::uitMultipleChanges) {
        for (auto& change : item.changes) {
            result = undoItem(*change.get()) || result;
        }
        setSize(doc_->getWidth(), doc_->getHeight());
        if (callback_) {
            callback_->canvasSizeChanged();
        }
    } else if (item.type == UndoHistoryItemType::uitDocumentChanged) {
        result = doc_->undo();
    } else if (item.type == UndoHistoryItemType::uitCropApplied) {
        result = doc_->undo();
        canvasWidth_ = doc_->getWidth();
        canvasHeight_ = doc_->getHeight();
        createDoubleBuffer();

        POINT p = item.elements[0].startPoint;

        for (auto& el : elementsOnCanvas_) {
            el->move(p.x, p.y, false);
        }
        if (callback_) {
            callback_->canvasSizeChanged();
        }
    } else if (item.type == UndoHistoryItemType::uitElementAdded) {
        for (auto& element : item.elements) {
            deleteMovableElement(element.movableElement);
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitElementRemoved) {
        // Insert elements in their initial positions
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            elementsOnCanvas_.insert(elementsOnCanvas_.begin() + it->pos, it->movableElement);
            if (it->movableElement->getType() == ElementType::etBlurringRectangle
                || it->movableElement->getType() == ElementType::etPixelateRectangle) {
                blurRectanglesCount_++;
            }
        }
        recalcStepNumbers();
        result = true;
    } else if (item.type == UndoHistoryItemType::uitElementForegroundColorChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            it->movableElement->setColor(it->color);
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitElementBackgroundColorChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            it->movableElement->setBackgroundColor(it->color);
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitPenSizeChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            it->movableElement->setPenSize(it->penSize);
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitRoundingRadiusChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            if (it->movableElement->getType() == ElementType::etFilledRoundedRectangle
                || it->movableElement->getType() == ElementType::etRoundedRectangle) {
                it->movableElement->setRoundingRadius(it->penSize);
            }
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitBlurRadiusChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            if (it->movableElement->getType() == ElementType::etBlurringRectangle
                || it->movableElement->getType() == ElementType::etPixelateRectangle) {
                auto blurRectangleItem = dynamic_cast<BlurringRectangle*>(it->movableElement);
                if (blurRectangleItem) {
                    blurRectangleItem->setBlurRadius(it->floatVal);
                }
            }
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitElementPositionChanged) {
        // Insert elements in their initial positions
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            MovableElement* el = it->movableElement;
            el->setStartPoint(it->startPoint);
            el->setEndPoint(it->endPoint);
            if (el->getType() == ElementType::etCrop) {
                onCropChanged(el->getX(), el->getY(), el->getWidth(), el->getHeight());
            }
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitTextChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            auto* textElement = dynamic_cast<TextElement*>(it->movableElement);
            textElement->restoreTextAndGeometry(it->rawText, it->TextEmpty, it->TextInputSize, it->TextFont,
                                                it->startPoint, it->endPoint);
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitFillBackgroundChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            dynamic_cast<TextElement*>(it->movableElement)->setFillBackground(it->penSize);
        }
        result = true;
    } else if (item.type == UndoHistoryItemType::uitInvertSelectionChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            dynamic_cast<BlurringRectangle*>(it->movableElement)->setInvertSelection(it->penSize);
        }
    } else if (item.type == UndoHistoryItemType::uitDrawBorderChanged) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            it->movableElement->setDrawBorder(it->penSize);
        }
    } else if (item.type == UndoHistoryItemType::SPEECH_BALLOON_SHAPE_CHANGED) {
        for (auto it = item.elements.rbegin(); it != item.elements.rend(); ++it) {
            auto* balloon = static_cast<SpeechBalloon*>(it->movableElement);
            balloon->setStartPoint(it->startPoint);
            balloon->setEndPoint(it->endPoint);
            balloon->setShape(it->PreviousSpeechBalloonShape, /*fitToInput=*/false);
        }
        selectionChanged();
        result = true;
    }
    return result;
}

void Canvas::rotate(Gdiplus::RotateFlipType angle) {
    if (angle == Gdiplus::RotateNoneFlipNone) {
        return;
    }
    bool oldCropValue = cropOnExport_;
    setCropOnExport(false);
    std::shared_ptr<Gdiplus::Bitmap> bmp = getBitmapForExport();
    bool justFlip
        = angle == Gdiplus::RotateNoneFlipX || angle == Gdiplus::RotateNoneFlipY || angle == Gdiplus::RotateNoneFlipXY;

    bmp->RotateFlip(angle);
    bmp = std::shared_ptr<Gdiplus::Bitmap>(bmp->Clone(0, 0, bmp->GetWidth(), bmp->GetHeight(), PixelFormat32bppARGB));
    doc_->updateBitmap(bmp);

    // Deleting all elements on canvas
    int deletedCount = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitElementRemoved;

    for (auto it = elementsOnCanvas_.begin(); it != elementsOnCanvas_.end();) {
        if (!justFlip || (*it)->getType() != ElementType::etCrop) {
            UndoHistoryItemElement uhie;
            uhie.movableElement = *it;
            uhie.pos = std::distance(elementsOnCanvas_.begin(), it);
            uhi->elements.push_back(std::move(uhie));
            it = elementsOnCanvas_.erase(it);
            deletedCount++;
        } else {
            ++it;
        }
    }

    auto historyItem = std::make_unique<UndoHistoryItem>();
    historyItem->type = UndoHistoryItemType::uitDocumentChanged;

    auto multiItem = std::make_unique<UndoHistoryItem>();
    multiItem->type = UndoHistoryItemType::uitMultipleChanges;
    if (deletedCount) {
        multiItem->changes.push_back(std::move(uhi));
    }
    multiItem->changes.push_back(std::move(historyItem));

    addUndoHistoryItem(std::move(multiItem));
    if (!justFlip) {
        showOverlay(false);
        setSize(bmp->GetWidth(), bmp->GetHeight());
        if (callback_) {
            callback_->canvasSizeChanged();
        }
    }

    if (deletedCount) {
        selectionChanged();
    }
    updateView();
    setCropOnExport(oldCropValue);
}

InputBoxControl* Canvas::attachInputBox(TextElement* textElement, const RECT& rect) {
    if (inputBoxOwner_ && inputBoxOwner_ != textElement) {
        inputBoxOwner_->setSelected(false);
    }
    if (!inputBox_) {
        auto inputBox = std::make_unique<InputBoxControl>(this);
        const DWORD rtlStyle = ServiceLocator::instance()->translator()->isRTL() ? WS_EX_LAYOUTRTL | WS_EX_RTLREADING : 0;
        if (!inputBox->Create(parentWindow_, rect, WS_CHILD | ES_MULTILINE | ES_WANTRETURN | ES_NOHIDESEL, rtlStyle)) {
            return nullptr;
        }
        inputBox->setWordWrap(false);
        inputBox->setAutoVerticalScroll(false);
        inputBox_ = std::move(inputBox);
    }
    inputBoxOwner_ = textElement;
    return inputBox_.get();
}

void Canvas::detachInputBox(TextElement* textElement) {
    if (inputBoxOwner_ == textElement) {
        inputBoxOwner_ = nullptr;
    }
}

InputBoxControl* Canvas::getInputBox() const {
    return inputBox_.get();
}

TextElement* Canvas::getCurrentlyEditedTextElement() const {
    return inputBoxOwner_ && inputBox_->isVisible() ? inputBoxOwner_ : nullptr;
}

size_t Canvas::unselectAllElements() {
    size_t count = 0;
    for (const auto& element : elementsOnCanvas_) {
        if (element->isSelected()) {
            element->setSelected(false);
            updateView(element->getPaintBoundingRect());
            count++;
        }
    }
    selectionChanged();
    return count;
}

bool Canvas::unselectElement(MovableElement* element) {
    if (element->isSelected()) {
        element->setSelected(false);
        updateView(element->getPaintBoundingRect());
        return true;
    }
    selectionChanged();
    return false;
}

HWND Canvas::getRichEditControl() const {
    return getCurrentlyEditedTextElement() ? inputBox_->m_hWnd : nullptr;
}

int Canvas::getNextNumber() {
    return nextNumber_++;
}

void Canvas::recalcStepNumbers() {
    nextNumber_ = stepInitialValue_;
    int count = 0;
    for (const auto& el : elementsOnCanvas_) {
        if (el->getType() == ElementType::etStepNumber) {
            auto* stepNumberElement = dynamic_cast<StepNumber*>(el);
            if (stepNumberElement) {
                stepNumberElement->setNumber(nextNumber_++);
                count++;
            }
        }
    }
    if (count) {
        updateView();
    }
}

void Canvas::setStepInitialValue(int value) {
    stepInitialValue_ = value;
    recalcStepNumbers();
}

Gdiplus::Graphics* Canvas::getGraphicsDevice() const {
    return bufferedGr_.get();
}

Gdiplus::Rect Canvas::lastAppliedCrop() const {
    return lastAppliedCrop_;
}

Gdiplus::Rect Canvas::lastCrop() const {
    for (const auto& el : elementsOnCanvas_) {
        if (el->getType() == ElementType::etCrop) {
            auto crop = dynamic_cast<Crop*>(el);
            if (crop) {
                return { crop->getX(), crop->getY(), crop->getWidth(), crop->getHeight() };
            }
        }
    }
    return lastAppliedCrop();
}

void Canvas::setStepFontSize(int fontSize) {
    stepFontSize_ = fontSize;
    for (const auto& el : elementsOnCanvas_) {
        if (el->getType() == ElementType::etStepNumber) {
            auto stepItem = dynamic_cast<StepNumber*>(el);
            if (stepItem) {
                stepItem->setFontSize(fontSize);
            }
        }
    }
    updateView();
}

int Canvas::getStepFontSize() const {
    return stepFontSize_;
}

void Canvas::setFillTextBackground(bool fill) {
    fillTextBackground_ = fill;
    size_t count = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitFillBackgroundChanged;

    for (auto& el : elementsOnCanvas_) {
        if (el->isSelected() && el->getType() == ElementType::etText) {
            auto* textEl = dynamic_cast<TextElement*>(el);
            if (textEl) {
                bool prev = textEl->getFillBackground();
                if (prev == fill) {
                    continue;
                }
                textEl->setFillBackground(fill);

                UndoHistoryItemElement uhie;
                uhie.pos = 0;
                uhie.movableElement = el;
                uhie.penSize = prev;
                uhi->elements.push_back(uhie);
                count++;
            }
        }
    }
    if (count) {
        addUndoHistoryItem(std::move(uhi));
        updateView();
    }
}

bool Canvas::getFillTextBackground() const {
    return fillTextBackground_;
}

void Canvas::setInvertSelection(bool invert) {
    invertSelection_ = invert;
    int count = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitInvertSelectionChanged;

    for (auto& el : elementsOnCanvas_) {
        if (el->isSelected()
            && (el->getType() == ElementType::etBlurringRectangle
                || el->getType() == ElementType::etPixelateRectangle)) {
            auto* blurEl = dynamic_cast<BlurringRectangle*>(el);
            if (blurEl) {
                bool prev = blurEl->getInvertSelection();
                if (prev == invert) {
                    continue;
                }
                blurEl->setInvertSelection(invert);

                UndoHistoryItemElement uhie;
                uhie.pos = 0;
                uhie.movableElement = el;
                uhie.penSize = prev;
                uhi->elements.push_back(uhie);
                count++;
            }
        }
    }
    if (count) {
        addUndoHistoryItem(std::move(uhi));
        updateView();
    }
}

bool Canvas::getInvertSelection() const {
    return invertSelection_;
}

void Canvas::setDrawBorder(bool enable) {
    drawBorder_ = enable;
    int count = 0;
    auto uhi = std::make_unique<UndoHistoryItem>();
    uhi->type = UndoHistoryItemType::uitDrawBorderChanged;

    for (auto& el : elementsOnCanvas_) {
        if (el->isSelected()
            && (el->getType() == ElementType::etFilledRectangle
                || el->getType() == ElementType::etFilledRoundedRectangle || el->getType() == ElementType::etEllipse)) {
            auto* blurEl = dynamic_cast<Rectangle*>(el);
            if (blurEl) {
                bool prev = blurEl->getDrawBorder();
                if (prev == enable) {
                    continue;
                }
                blurEl->setDrawBorder(enable);

                UndoHistoryItemElement uhie;
                uhie.pos = 0;
                uhie.movableElement = el;
                uhie.penSize = prev;
                uhi->elements.push_back(uhie);
                count++;
            }
        }
    }
    if (count) {
        addUndoHistoryItem(std::move(uhi));
        updateView();
    }
}

bool Canvas::getDrawBorder() const {
    return drawBorder_;
}

void Canvas::setArrowMode(Arrow::ArrowMode arrowMode) {
    arrowMode_ = arrowMode;
}

Arrow::ArrowMode Canvas::getArrowMode() const {
    return arrowMode_;
}

void Canvas::setSpeechBalloonShape(SpeechBalloonShape shape) {
    auto history = std::make_unique<UndoHistoryItem>();
    history->type = UndoHistoryItemType::SPEECH_BALLOON_SHAPE_CHANGED;
    bool hasSelectedBalloon = false;
    for (auto* element : elementsOnCanvas_) {
        if (!element->isSelected() || element->getType() != ElementType::etSpeechBalloon) {
            continue;
        }
        hasSelectedBalloon = true;
        auto* balloon = static_cast<SpeechBalloon*>(element);
        if (balloon->getShape() == shape) {
            continue;
        }

        UndoHistoryItemElement previous;
        previous.movableElement = balloon;
        previous.startPoint = balloon->getStartPoint();
        previous.endPoint = balloon->getEndPoint();
        previous.PreviousSpeechBalloonShape = balloon->getShape();
        history->elements.push_back(previous);
        balloon->setShape(shape);
    }
    if (!hasSelectedBalloon) {
        speechBalloonShape_ = shape;
    } else if (!history->elements.empty()) {
        addUndoHistoryItem(std::move(history));
    }
}

SpeechBalloonShape Canvas::getSpeechBalloonShape() const {
    return speechBalloonShape_;
}

std::optional<SpeechBalloonShape> Canvas::getSelectedSpeechBalloonShape() const {
    for (const auto* element : elementsOnCanvas_) {
        if (element->isSelected() && element->getType() == ElementType::etSpeechBalloon) {
            return static_cast<const SpeechBalloon*>(element)->getShape();
        }
    }
    return std::nullopt;
}

bool Canvas::applyCurrentOperation() {
    return currentDrawingTool_->applyOperation();
}

bool Canvas::cancelCurrentOperation() {
    return currentDrawingTool_->cancelOperation();
}

void Canvas::applyCrop(Crop* crop) {
    int cropX = crop->getX();
    int cropY = crop->getY();
    int cropWidth = crop->getWidth();
    int cropHeight = crop->getHeight();

    doc_->applyCrop(cropX, cropY, cropWidth, cropHeight);
    lastAppliedCrop_ = Gdiplus::Rect(cropX, cropY, cropWidth, cropHeight);

    auto historyItem = std::make_unique<UndoHistoryItem>();
    historyItem->type = UndoHistoryItemType::uitCropApplied;
    UndoHistoryItemElement element;
    element.startPoint = { cropX, cropY };
    element.endPoint = { cropX + cropWidth, cropY + cropHeight };
    historyItem->elements.push_back(element);
    addUndoHistoryItem(std::move(historyItem));
    canvasWidth_ = cropWidth;
    canvasHeight_ = cropHeight;
    for (auto& el : elementsOnCanvas_) {
        if (el != crop) {
            el->move(-cropX, -cropY, false);
        }
    }
    createDoubleBuffer();
    if (callback_) {
        callback_->canvasSizeChanged();
    }
}

bool Canvas::hasElementOfType(ElementType type) const {
    for (const auto& el : elementsOnCanvas_) {
        if (el->getType() == type) {
            return true;
        }
    }
    return false;
}

void Canvas::setCropOnExport(bool crop) {
    cropOnExport_ = crop;
}

bool Canvas::getCropOnExport() const {
    return cropOnExport_;
}

void Canvas::setDpi(float dpiX, float dpiY) {
    dpiX_ = dpiX;
    dpiY_ = dpiY;
}

std::pair<float, float> Canvas::getDpi() const {
    return { dpiX_, dpiY_ };
}

}
