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

Canvas::Canvas(HWND parent, const OptionCollection& options, bool disableShadows) :
    defaults_(options), disableShadows_(disableShadows) {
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
    selection_ = nullptr;
    canvasChanged_ = true;
    fullRender_ = true;
    blurRectanglesCount_ = 0;
    currentDrawingTool_ = nullptr;
    isDocumentModified_ = false;
    doc_ = nullptr;
    canvasWidth_ = 1;
    canvasHeight_ = 1;
    nextNumber_ = defaults_.forTool(DrawingToolType::dtStepNumber).get<int>(OptionId::FIRST_NUMBER);
    cropOnExport_ = true;
    manipulationStarted_ = false;
    dpiX_ = 1.0f;
    dpiY_ = 1.0f;
    createDoubleBuffer();
}

Canvas::~Canvas() {
    delete currentDrawingTool_;
    delete overlay_;
    delete selection_;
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
        if (mouseDown_) {
            if (drawingToolType_ == DrawingToolType::dtMarker && currentDrawingTool_) {
                currentDrawingTool_->applyOperation();
            }
            mouseDown_ = false;
            setDraggingElement(false);
            onDrawingStateChanged();
        }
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
                strokeBounds_ = { };
                ::SetCapture(parentWindow_);
                onDrawingStateChanged();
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
            setDraggingElement(false);
            ::ReleaseCapture();
            onDrawingStateChanged();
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

RECT Canvas::drawingBounds() const {
    if (auto* element = selectedElement())
        return element->getPaintBoundingRect();
    return strokeBounds_;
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

    previewBitmap();
    if (!blitBitmap(dc, visibleRect, scrollOffset)) {
        return;
    }

    // Keep grips and crop shading out of the image sampled by the magnifier and color picker.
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
    if (auto* text = activeTextElement()) {
        inputBox_->renderCaret(graphics, text->getInputBoxRect());
    }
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

MovableElement* Canvas::selectedElement() const {
    for (auto* element : elementsOnCanvas_) {
        if (element->isSelected())
            return element;
    }
    return nullptr;
}

const OptionList& Canvas::activeOptions() const {
    if (auto* element = selectedElement())
        return element->options();
    return defaults_.forTool(drawingToolType_ == DrawingToolType::dtColorPicker ? previousDrawingTool_
                                                                                : drawingToolType_);
}

void Canvas::updateToolOptions() {
    if (currentDrawingTool_) {
        currentDrawingTool_->setOptions(defaults_.forTool(drawingToolType_));
    }
}

int Canvas::getPenSize() const {
    return activeOptions().get<int>(OptionId::PEN_SIZE, 1);
}

void Canvas::setForegroundColor(Gdiplus::Color color) {
    defaults_.setColors(color, defaults_.backgroundColor());
    updateToolOptions();
    onOptionsChanged();
}

void Canvas::setBackgroundColor(Gdiplus::Color color) {
    defaults_.setColors(defaults_.foregroundColor(), color);
    updateToolOptions();
    onOptionsChanged();
}

void Canvas::changeOption(OptionId id, const OptionValue& value, DWORD fontMask) {
    if (auto* element = selectedElement()) {
        element->options().set(id, value, fontMask);
        return;
    }
    auto& list = defaults_.forTool(activeOptions().type());
    const auto* option = list.find(id);
    if (!option || !option->accepts(value))
        return;
    if (id == OptionId::FOREGROUND)
        return setForegroundColor(std::get<Gdiplus::Color>(value));
    if (id == OptionId::BACKGROUND)
        return setBackgroundColor(std::get<Gdiplus::Color>(value));
    const auto old = option->value();
    if (!list.set(id, value, fontMask))
        return;
    if (id == OptionId::FIRST_NUMBER) {
        // The first number affects the entire sequence, even without a selection.
        elementOptionChanged(nullptr, *option, old, 0);
        return;
    }
    updateToolOptions();
    onOptionsChanged();
}

void Canvas::beginOptionEdit() {
    editingOption_ = true;
}

void Canvas::endOptionEdit() {
    editingOption_ = false;
    if (!pendingEdit_)
        return;
    auto item = std::move(pendingEdit_);
    const auto& change = item->elements.front();
    const auto& list
        = change.movableElement ? change.movableElement->options() : defaults_.forTool(DrawingToolType::dtStepNumber);
    if (!EqualOptionValues(change.PreviousValue, list.find(change.Id)->value()))
        addUndoHistoryItem(std::move(item));
}

void Canvas::elementOptionChanged(MovableElement* element, const AbstractOption& option, const OptionValue& previous,
                                  DWORD fontMask) {
    const auto id = option.Id;
    if (pendingEdit_
        && (pendingEdit_->elements.front().Id != id || pendingEdit_->elements.front().movableElement != element)) {
        endOptionEdit();
    }
    auto* text = dynamic_cast<TextElement*>(element);
    const bool formatting = text && (id == OptionId::FONT || id == OptionId::TEXT_COLOR || id == OptionId::ALIGNMENT);
    if (!pendingEdit_ && (element || hasElementOfType(ElementType::etStepNumber))) {
        if (text && text->inputBox_)
            text->storeText(true);
        pendingEdit_ = std::make_unique<UndoHistoryItem>();
        pendingEdit_->type = UndoHistoryItemType::OPTION_CHANGED;
        auto& change = pendingEdit_->elements.emplace_back();
        change.movableElement = element;
        change.Id = id;
        change.PreviousValue = previous;
        if (element) {
            change.startPoint = element->getStartPoint();
            change.endPoint = element->getEndPoint();
        }
        if (formatting) {
            change.Text = text->snapshot();
            change.Text->Font = text->getFont();
        }
    }
    if (element) {
        element->applyOption(id, fontMask, false);
        if (formatting && text->inputBox_)
            text->storeText(false);
        defaults_.remember(element->options());
    }
    if (id == OptionId::FIRST_NUMBER)
        recalcStepNumbers();
    if (!editingOption_)
        endOptionEdit();
    updateToolOptions();
    updateView();
    onOptionsChanged();
}

AbstractDrawingTool* Canvas::setDrawingToolType(DrawingToolType toolType, bool notify) {
    if (drawingToolType_ == toolType) {
        return currentDrawingTool_;
    }
    setDraggingElement(false);
    previousDrawingTool_ = drawingToolType_;
    drawingToolType_ = toolType;
    if (previousDrawingTool_ == DrawingToolType::ZOOM) {
        setCursor(CursorType::ctDefault);
    }
    if (toolType != DrawingToolType::dtColorPicker) {
        unselectAllElements();
    }

    if (previousDrawingTool_ == DrawingToolType::dtCrop && !hasElementOfType(ElementType::etCrop)) {
        showOverlay(false);
    }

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
    updateToolOptions();
    onOptionsChanged();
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
        element->options().setListener(
            [this, element](const AbstractOption& option, const OptionValue& previous, DWORD fontMask) {
                elementOptionChanged(element, option, previous, fontMask);
            });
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
            if (dynamic_cast<BlurringRectangle*>(uhie.movableElement))
                --blurRectanglesCount_;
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
    endOptionEdit();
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
    // Raster strokes have no selectable element. Accumulate their painted area across repaints.
    if (mouseDown_
        && (drawingToolType_ == DrawingToolType::dtBrush || drawingToolType_ == DrawingToolType::dtMarker
            || drawingToolType_ == DrawingToolType::dtPen || drawingToolType_ == DrawingToolType::dtBlur)) {
        UnionRect(&strokeBounds_, &strokeBounds_, &boundingRect);
    }
    if (draggingElement_) {
        // Test the original damage only. Expanding it to erase a whole shadow must not hide its neighbors.
        const RECT damage = { newRect.X, newRect.Y, newRect.GetRight(), newRect.GetBottom() };
        for (auto* element : elementsOnCanvas_) {
            if (hiddenShadows_.contains(element))
                continue;
            const RECT bounds = element->getPaintBoundingRect();
            RECT intersection;
            if (IntersectRect(&intersection, &damage, &bounds) && element->options().get<bool>(OptionId::SHADOW)) {
                hiddenShadows_.insert(element);
                Rect::Union(newRect, newRect,
                            Rect(bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top));
            }
        }
        newRect.Intersect(Rect(0, 0, canvasWidth_, canvasHeight_));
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

void Canvas::setDraggingElement(bool dragging) {
    if (disableShadows_ || draggingElement_ == dragging)
        return;

    draggingElement_ = dragging;
    if (dragging || hiddenShadows_.empty())
        return;

    RECT bounds { };
    for (auto* element : elementsOnCanvas_) {
        if (hiddenShadows_.contains(element)) {
            const RECT rect = element->getPaintBoundingRect();
            UnionRect(&bounds, &bounds, &rect);
        }
    }
    hiddenShadows_.clear();
    if (!IsRectEmpty(&bounds))
        updateView(bounds);
}

void Canvas::renderInBuffer(Gdiplus::Rect rc, bool forExport) {
    using namespace Gdiplus;
    if (buffer_.use_count() > 1) {
        // An exported bitmap can outlive the next preview repaint.
        createDoubleBuffer();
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

        if (!disableShadows_ && (forExport || !hiddenShadows_.contains(element)))
            element->renderShadow(bufferedGr_.get(), rc);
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

Gdiplus::Bitmap& Canvas::previewBitmap() {
    if (canvasChanged_ || fullRender_)
        renderInBuffer(updatedRect_);
    return *buffer_;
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

    return previewBitmap().GetPixel(imagePoint.x, imagePoint.y, &color) == Gdiplus::Ok;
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
    endOptionEdit();
    auto* previousText = inputBoxOwner_;
    const bool editingText = getCurrentlyEditedTextElement() != nullptr;
    if (previousText)
        previousText->setSelected(false);

    if (undoHistory_.empty()) {
        if (previousText)
            selectionChanged();
        return false;
    }
    bool result = false;
    auto& item = undoHistory_.top();

    result = undoItem(*item);
    const bool reselect = previousText && item->type == UndoHistoryItemType::OPTION_CHANGED
        && item->elements.front().movableElement == previousText;
    if (result) {
        undoHistory_.pop();
        setDocumentModified(true);
        if (reselect) {
            previousText->setSelected(true);
            if (editingText)
                previousText->beginEdit();
        }
    }
    selectionChanged();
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
    } else if (item.type == UndoHistoryItemType::OPTION_CHANGED) {
        auto& change = item.elements.front();
        auto* element = change.movableElement;
        if (change.Id == OptionId::FIRST_NUMBER) {
            defaults_.forTool(DrawingToolType::dtStepNumber).set(change.Id, change.PreviousValue);
            recalcStepNumbers();
        } else {
            if (change.Text) {
                static_cast<TextElement*>(element)->restoreSnapshot(*change.Text, change.startPoint, change.endPoint);
            } else {
                if (change.Id == OptionId::SHAPE) {
                    element->setStartPoint(change.startPoint);
                    element->setEndPoint(change.endPoint);
                }
                element->options().sync(change.Id, change.PreviousValue);
                element->applyOption(change.Id, 0, true);
                if (change.Id == OptionId::STEP_SIZE) {
                    element->setStartPoint(change.startPoint);
                    element->setEndPoint(change.endPoint);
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
            textElement->restoreSnapshot(*it->Text, it->startPoint, it->endPoint);
        }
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
        selectionChanged();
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
    const int first = defaults_.forTool(DrawingToolType::dtStepNumber).get<int>(OptionId::FIRST_NUMBER);
    nextNumber_ = first;
    int count = 0;
    for (const auto& el : elementsOnCanvas_) {
        if (el->getType() == ElementType::etStepNumber) {
            auto* stepNumberElement = dynamic_cast<StepNumber*>(el);
            if (stepNumberElement) {
                stepNumberElement->options().sync(OptionId::FIRST_NUMBER, first);
                stepNumberElement->setNumber(nextNumber_++);
                count++;
            }
        }
    }
    if (count) {
        updateView();
    }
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
