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

#include "MovableElements.h"

#include <Windows.ApplicationModel.Appointments.h>
#include <algorithm>
#include <cmath>
#include <utility>

#include "3rdpart/GdiPlusH.h"
#include "Canvas.h"
#include "Core/Images/Utils.h"
#include "Gui/GuiTools.h"
#include "Region.h"

namespace ImageEditor {

Line::Line(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY) :
    MovableElement(canvas, std::move(options)) {
    startPoint_.x = startX;
    startPoint_.y = startY;
    endPoint_.x = endX;
    endPoint_.y = endY;
    drawDashedRectangle_ = false;
    grips_.resize(2);
}

void Line::setEndPoint(POINT endPoint) {
    int kAccuracy = 7;
    if (abs(endPoint.y - startPoint_.y) < kAccuracy) {
        endPoint.y = startPoint_.y;
    } else if (abs(endPoint.x - startPoint_.x) < kAccuracy) {
        endPoint.x = startPoint_.x;
    }
    DrawingElement::setEndPoint(endPoint);
}

void Line::render(Painter* gr) {
    using namespace Gdiplus;
    if (!gr) {
        return;
    }
    Pen pen(color_, static_cast<REAL>(penSize_));
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    // CustomLineCap cap()
    // pen.SetCustomStartCap()
    gr->DrawLine(&pen, startPoint_.x, startPoint_.y, endPoint_.x, endPoint_.y);
}

void Line::getAffectedSegments(AffectedSegments* segments) {
    int x0 = startPoint_.x;
    int y0 = startPoint_.y;
    int x1 = endPoint_.x;
    int y1 = endPoint_.y;

    int xStart = (std::min<>(x0, x1) / AffectedSegments::kSegmentSize + 1) * AffectedSegments::kSegmentSize;
    int xEnd = (std::max<>(x0, x1) / AffectedSegments::kSegmentSize) * AffectedSegments::kSegmentSize;

    x0 = startPoint_.x;
    x1 = endPoint_.x;
    y0 = startPoint_.y;
    y1 = endPoint_.y;
    segments->markPoint(x0, y0);
    segments->markPoint(x1, y1);

    for (int x = xStart; x <= xEnd; x += AffectedSegments::kSegmentSize) {
        int y = -1;
        if (x1 - x0 != 0) {
            y = y0 + (x - x0) * (y1 - y0) / (x1 - x0);
        }

        segments->markRect(x - penSize_, y - penSize_, penSize_ * 2, penSize_ * 2);
    }

    int yStart = (std::min<>(y0, y1) / AffectedSegments::kSegmentSize + 1) * AffectedSegments::kSegmentSize;
    int yEnd = (std::max<>(y0, y1) / AffectedSegments::kSegmentSize) * AffectedSegments::kSegmentSize;

    for (int y = yStart; y <= yEnd; y += AffectedSegments::kSegmentSize) {
        int x = -1;
        if (y1 - y0 != 0) {
            x = x0 + (y - y0) * (x1 - x0) / (y1 - y0);
        }

        segments->markRect(x - penSize_, y - penSize_, penSize_ * 2, penSize_ * 2);
    }
}

void Line::createGrips() {
    Grip grip1;
    Grip grip2;
    grip1.pt.x = startPoint_.x;
    grip1.pt.y = startPoint_.y;
    grip1.gpt = MovableElement::GripPointType::gptStartPoint;
    grip2.pt.x = endPoint_.x;
    grip2.pt.y = endPoint_.y;
    grip2.gpt = MovableElement::GripPointType::gptEndPoint;

    if (grip1.pt.x <= grip2.pt.x) {
        if (grip1.pt.y <= grip2.pt.y) {
            grip1.bt = BoundaryType::btTopLeft;
            grip2.bt = BoundaryType::btBottomRight;
        } else {
            grip1.bt = BoundaryType::btBottomLeft;
            grip2.bt = BoundaryType::btTopRight;
        }
    } else {
        if (grip2.pt.y > grip1.pt.y) {
            grip1.bt = BoundaryType::btTopRight;
            grip2.bt = BoundaryType::btBottomLeft;
        } else {
            grip1.bt = BoundaryType::btBottomRight;
            grip2.bt = BoundaryType::btTopLeft;
        }
    }
    grips_[0] = grip1;
    grips_[1] = grip2;
}

bool Line::isItemAtPos(int x, int y) {
    int itemX = getX();
    int itemY = getY();
    int itemWidth = getWidth();
    int itemHeight = getHeight();
    int selectRadius = (std::max<int>)(kSelectRadius, penSize_);
    // Line equation
    if (endPoint_.x - startPoint_.x != 0) {
        float k = float(endPoint_.y - startPoint_.y) / float(endPoint_.x - startPoint_.x);
        float b = float(endPoint_.x * startPoint_.y - startPoint_.x * endPoint_.y) / float(endPoint_.x - startPoint_.x);
        if (abs(y - (k * x + b)) <= selectRadius && x >= itemX - selectRadius
            && x <= itemX + itemWidth + selectRadius) {
            return true;
        }
    }

    if (endPoint_.y - startPoint_.y != 0) {
        float k = float(endPoint_.x - startPoint_.x) / float(endPoint_.y - startPoint_.y);
        float b = float(endPoint_.y * startPoint_.x - startPoint_.y * endPoint_.x) / float(endPoint_.y - startPoint_.y);
        if (abs(x - (k * y + b)) <= selectRadius && y >= itemY - selectRadius
            && y <= itemY + itemHeight + selectRadius) {
            return true;
        }
    }
    return false;
}

ImageEditor::ElementType Line::getType() const {
    return ElementType::etLine;
}

TextElement::TextElement(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX,
                         int endY, bool filled) :
    MovableElement(canvas, std::move(options)), font_(options_->get<LOGFONT>(OptionId::FONT)), storedFont_(font_) {
    startPoint_.x = startX;
    startPoint_.y = startY;
    endPoint_.x = endX;
    endPoint_.y = endY;
    firstEdit_ = true;
    fillBackground_ = options_->get<bool>(OptionId::FILL, filled);
    textColor_ = options_->get<Gdiplus::Color>(OptionId::TEXT_COLOR);
    textAlignment_ = static_cast<WORD>(options_->get<int>(OptionId::ALIGNMENT));
}

void TextElement::applyOption(OptionId id, DWORD fontMask, bool restoring) {
    MovableElement::applyOption(id, fontMask, restoring);
    if (id == OptionId::FONT) {
        constexpr DWORD FULL_MASK
            = CFM_FACE | CFM_SIZE | CFM_CHARSET | CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT | CFM_OFFSET;
        setFont(options_->get<LOGFONT>(id), fontMask ? fontMask : FULL_MASK);
    }
    if (id == OptionId::TEXT_COLOR)
        setTextColor(options_->get<Gdiplus::Color>(id));
    if (id == OptionId::ALIGNMENT)
        setTextAlignment(static_cast<WORD>(options_->get<int>(id)));
    if (id == OptionId::FILL)
        setFillBackground(options_->get<bool>(id));
}

void TextElement::renderShape(Painter* graphics) {
    using namespace Gdiplus;
    if (!fillBackground_ && !penSize_)
        return;
    // Keep the entire stroke outside the text box so its width never affects line wrapping.
    const int inset = (penSize_ + 1) / 2;
    const Rect bounds(getX() - inset, getY() - inset, getWidth() + penSize_, getHeight() + penSize_);
    const int diameter = std::min({ roundingRadius_ * 2, bounds.Width, bounds.Height });
    SolidBrush fill(backgroundColor_);
    Pen border(color_, static_cast<REAL>(penSize_));
    const auto previous = graphics->GetSmoothingMode();
    if (diameter > 0) {
        graphics->SetSmoothingMode(SmoothingModeAntiAlias);
        ImageUtils::DrawRoundedRectangle(graphics, bounds, diameter, penSize_ ? &border : nullptr,
                                         fillBackground_ ? &fill : nullptr);
    } else {
        graphics->SetSmoothingMode(SmoothingModeNone);
        if (fillBackground_)
            graphics->FillRectangle(&fill, bounds);
        if (penSize_)
            graphics->DrawRectangle(&border, bounds);
    }
    graphics->SetSmoothingMode(previous);
}

void TextElement::render(Painter* gr) {
    using namespace Gdiplus;
    if (!gr) {
        return;
    }

    drawDashedRectangle_ = isSelected() || firstEdit_;
    const Rect layout = getInputBoxRect();
    renderShape(gr);
    // RichEdit needs the same rounded frame on its copy of the canvas background.
    if (backgroundBitmap_ && roundingRadius_ && (fillBackground_ || penSize_)) {
        Graphics backdrop(backgroundBitmap_.get());
        backdrop.TranslateTransform(static_cast<REAL>(-layout.X), static_cast<REAL>(-layout.Y));
        renderShape(&backdrop);
    }
    renderText(gr, layout);
}

void TextElement::renderText(Painter* graphics, const Gdiplus::Rect& layout) {
    const bool roundedFill = getType() == ElementType::etText && roundingRadius_ > 0;
    auto* background = fillBackground_ && !roundedFill ? nullptr : backgroundBitmap_.get();
    if (inputBox_) {
        inputBox_->render(graphics, background, backgroundColor_, layout);
    } else if (!storedTextEmpty_) {
        if (auto* control = canvas_->getInputBox()) {
            control->renderStoredText(graphics, background, backgroundColor_, layout, rawText_, storedFont_, textColor_,
                                      renderCache_);
        }
    }
}

void TextElement::getAffectedSegments(AffectedSegments* segments) {
    const RECT bounds = getPaintBoundingRect();
    segments->markRect(bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top);
}

void TextElement::resize(int width, int height) {
    const RECT oldPaintRect = getPaintBoundingRect();
    MovableElement::resize(width, height);
    updateAfterResize(oldPaintRect);
}

void TextElement::updateAfterResize(const RECT& oldPaintRect) {
    if (inputBox_) {
        const Gdiplus::Rect inputRect = getInputBoxRect();
        inputBox_->resize(inputRect.X, inputRect.Y, inputRect.Width, inputRect.Height, grips_);
    }
    const RECT newPaintRect = getPaintBoundingRect();
    RECT updateRect;
    UnionRect(&updateRect, &oldPaintRect, &newPaintRect);
    canvas_->updateView(updateRect);
}

void TextElement::attachInputBox() {
    if (inputBox_) {
        return;
    }

    const auto layout = getInputBoxRect();
    auto* control = canvas_->attachInputBox(this, { layout.X, layout.Y, layout.GetRight(), layout.GetBottom() });
    if (!control) {
        return;
    }
    control->resize(layout.X, layout.Y, layout.Width, layout.Height, grips_);
    if (!control->loadForEditing(rawText_, storedFont_, textColor_)) {
        canvas_->detachInputBox(this);
        return;
    }
    control->resize(layout.X, layout.Y, layout.Width, layout.Height, grips_);
    if (rawText_.empty())
        control->setTextAlignment(textAlignment_);
    inputBox_ = control;
    originalRawText_ = inputBox_->getRawText();
    originalTextStartPoint_ = startPoint_;
    originalTextEndPoint_ = endPoint_;
    originalInputSize_ = measuredInputSize_;

    using namespace std::placeholders;
    inputConnections_.emplace_back(inputBox_->onTextChanged.connect(std::bind(&TextElement::onTextChanged, this, _1)));
    inputConnections_.emplace_back(inputBox_->onEditCanceled.connect(std::bind(&TextElement::onEditCanceled, this)));
    inputConnections_.emplace_back(inputBox_->onEditFinished.connect(std::bind(&TextElement::onEditFinished, this)));
    inputConnections_.emplace_back(inputBox_->onResized.connect(std::bind(&TextElement::onControlResized, this, _1, _2)));
    inputConnections_.emplace_back(
        inputBox_->onSelectionChanged.connect(std::bind(&TextElement::onSelectionChanged, this, _1, _2, _3, _4)));
}

void TextElement::setFont(LOGFONT font, DWORD changeMask) {
    font_ = font;
    if (!inputBox_ || inputBox_->isEmpty())
        storedFont_ = font;
    if (inputBox_) {
        inputBox_->setFont(font, changeMask);
    }
}

void TextElement::setTextAlignment(WORD alignment) {
    textAlignment_ = alignment;
    if (inputBox_) {
        inputBox_->setTextAlignment(alignment);
    }
}

WORD TextElement::getTextAlignment() const {
    return inputBox_ ? inputBox_->getTextAlignment() : textAlignment_;
}

LOGFONT TextElement::getFont() const {
    return font_;
}

InputBox* TextElement::getInputBox() const {
    return inputBox_;
}

bool TextElement::hasRenderableText() const {
    return inputBox_ || !storedTextEmpty_;
}

void TextElement::onTextChanged(LPCTSTR text) {
    canvas_->updateView(getPaintBoundingRect());
}

void TextElement::onEditCanceled() {
    const bool deleteElement = isEmpty();
    const RECT paintRect = getPaintBoundingRect();
    MovableElement::setSelected(false);
    endEdit(false);

    if (deleteElement) {
        canvas_->cancelAddingMovableElement(this);
    }
    canvas_->selectionChanged();
    canvas_->updateView(paintRect);
}

void TextElement::onEditFinished() {
    setSelected(false);
    canvas_->selectionChanged();

    canvas_->updateView(getPaintBoundingRect());
}

void TextElement::onControlResized(int w, int h) {
    RECT oldPaintRect = getPaintBoundingRect();
    MovableElement::resize(w + 6, h + 6);
    RECT newPaintRect = getPaintBoundingRect();
    RECT updateRect;
    UnionRect(&updateRect, &oldPaintRect, &newPaintRect);
    canvas_->updateView(updateRect);
}

void TextElement::setTextColor(Gdiplus::Color color) {
    textColor_ = color;
    applyTextColor();
}

Gdiplus::Color TextElement::getTextColor() const {
    return textColor_;
}

void TextElement::applyTextColor() {
    if (inputBox_) {
        inputBox_->setTextColor(textColor_);
    }
}

void TextElement::onSelectionChanged(int min, int max, LOGFONT font, Gdiplus::Color color) {
    font_ = font;
    textColor_ = color;
    textAlignment_ = getTextAlignment();
    options_->sync(OptionId::FONT, font);
    options_->sync(OptionId::TEXT_COLOR, color);
    options_->sync(OptionId::ALIGNMENT, int(textAlignment_));
    canvas_->onOptionsChanged();
}

void TextElement::setColor(Gdiplus::Color color) {
    MovableElement::setColor(color);
}

bool TextElement::isEmpty() const {
    return firstEdit_ && (inputBox_ ? inputBox_->isEmpty() : storedTextEmpty_);
}

ElementType TextElement::getType() const {
    return ElementType::etText;
}

void TextElement::setSelected(bool selected) {
    MovableElement::setSelected(selected);
    if (selected) {
        attachInputBox();
    } else {
        endEdit(true);
    }
}

void TextElement::beginEdit() {
    if (inputBox_ && !inputBox_->isVisible()) {
        canvas_->onTextEditStarted(this);
        inputBox_->show(true);
    }
}

void TextElement::endEdit(bool save) {
    if (!inputBox_) {
        return;
    }
    storeText(save);
    firstEdit_ = false;
    const bool wasVisible = inputBox_->isVisible();
    inputConnections_.clear();
    inputBox_->show(false);
    inputBox_ = nullptr;
    canvas_->detachInputBox(this);
    if (wasVisible) {
        canvas_->onTextEditFinished(this);
    }
}

void TextElement::storeText(bool saveToHistory) {
    std::string currentText = inputBox_->getRawText();
    const bool empty = inputBox_->isEmpty();
    if (currentText.empty() && !empty) {
        return;
    }
    const bool changed = currentText != originalRawText_;
    if (changed && saveToHistory) {
        auto uhi = std::make_unique<Canvas::UndoHistoryItem>();
        Canvas::UndoHistoryItemElement uhie;
        uhi->type = Canvas::UndoHistoryItemType::uitTextChanged;
        uhie.movableElement = this;
        uhie.Text = snapshot();
        uhie.Text->InputSize = originalInputSize_;
        uhie.startPoint = originalTextStartPoint_;
        uhie.endPoint = originalTextEndPoint_;
        uhi->elements.push_back(uhie);

        canvas_->addUndoHistoryItem(std::move(uhi));
    }
    if (changed) {
        originalRawText_ = currentText;
        rawText_ = std::move(currentText);
        storedFont_ = font_;
        renderCache_ = { };
    }
    storedTextEmpty_ = empty;
    textAlignment_ = inputBox_->getTextAlignment();
    originalTextStartPoint_ = startPoint_;
    originalTextEndPoint_ = endPoint_;
    originalInputSize_ = measuredInputSize_;
}

TextSnapshot TextElement::snapshot() const {
    return { rawText_, measuredInputSize_, storedFont_, textColor_, textAlignment_, storedTextEmpty_ };
}

void TextElement::restoreSnapshot(const TextSnapshot& snapshot, POINT startPoint, POINT endPoint) {
    rawText_ = snapshot.RawText;
    storedTextEmpty_ = snapshot.Empty;
    measuredInputSize_ = snapshot.InputSize;
    font_ = storedFont_ = snapshot.Font;
    textColor_ = snapshot.Color;
    textAlignment_ = snapshot.Alignment;
    options_->sync(OptionId::FONT, font_);
    options_->sync(OptionId::TEXT_COLOR, textColor_);
    options_->sync(OptionId::ALIGNMENT, int(textAlignment_));
    startPoint_ = startPoint;
    endPoint_ = endPoint;
    renderCache_ = { };
}

void TextElement::setFillBackground(bool fill) {
    fillBackground_ = fill;
}

bool TextElement::getFillBackground() const {
    return fillBackground_;
}


void TextElement::setPos(int x, int y) {
    MovableElement::setPos(x, y);
    if (inputBox_) {
        const Gdiplus::Rect inputRect = getInputBoxRect();
        inputBox_->resize(inputRect.X, inputRect.Y, inputRect.Width, inputRect.Height, grips_);
    }
}

bool TextElement::move(int offsetX, int offsetY, bool checkBounds /*= true*/) {
    bool res = MovableElement::move(offsetX, offsetY, checkBounds);
    if (inputBox_) {
        const Gdiplus::Rect inputRect = getInputBoxRect();
        inputBox_->resize(inputRect.X, inputRect.Y, inputRect.Width, inputRect.Height, grips_);
    }
    return res;
}

void TextElement::prepareBackground(Gdiplus::Bitmap* source) {
    Gdiplus::Rect rc = getInputBoxRect();
    if (rc.IsEmptyArea()) {
        backgroundBitmap_.reset();
        return;
    }
    if (!backgroundBitmap_ || backgroundBitmap_->GetWidth() != static_cast<UINT>(rc.Width)
        || backgroundBitmap_->GetHeight() != static_cast<UINT>(rc.Height)) {
        backgroundBitmap_ = std::make_unique<Gdiplus::Bitmap>(rc.Width, rc.Height, PixelFormat32bppPARGB);
    }
    Gdiplus::Graphics tempGraphics(backgroundBitmap_.get());
    tempGraphics.Clear(Gdiplus::Color::Transparent);
    // Copy the required area.
    tempGraphics.DrawImage(source, Gdiplus::Rect(0, 0, rc.Width, rc.Height), rc.X, rc.Y, rc.Width, rc.Height,
                           Gdiplus::UnitPixel);
}

Gdiplus::Rect TextElement::getInputBoxRect() {
    return { getX() + 3, getY() + 3, (std::max)(1, getWidth() - 6), (std::max)(1, getHeight() - 6) };
}

Crop::Crop(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY) :
    MovableElement(canvas, std::move(options)) {
    startPoint_.x = startX;
    startPoint_.y = startY;
    endPoint_.x = endX;
    endPoint_.y = endY;
}

void Crop::render(Painter* gr) {
    MovableElement::render(gr);
}

void Crop::getAffectedSegments(AffectedSegments* segments) {
    int x = getX();
    int y = getY();
    int width = getWidth();
    int height = getHeight();

    // segments->markRect( x, y, width, height );
    segments->markRect(x, y, width, penSize_); // top
    segments->markRect(x, y, penSize_, height); // left
    segments->markRect(x, y + height - penSize_, width, penSize_); // bottom
    segments->markRect(x + width - penSize_, y, penSize_, height); // right
}

ImageEditor::ElementType Crop::getType() const {
    return ElementType::etCrop;
}

void Crop::setPos(int x, int y) {
    return MovableElement::setPos(x, y);
}

bool Crop::move(int offsetX, int offsetY, bool checkBounds) {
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
        if (newX < 0 || newX >= canvasWidth || newRight < 0 || newRight >= canvasWidth) {
            offsetX = 0;
        }
        if (newY < 0 || newY >= canvasHeight || newBottom < 0 || newBottom >= canvasHeight) {
            offsetY = 0;
        }
    }

    if (offsetX == 0 && offsetY == 0) {
        return false;
    }
    return MovableElement::move(offsetX, offsetY, true);
}

void Crop::resize(int width, int height) {
    int canvasWidth = canvas_->getWidth();
    int canvasHeight = canvas_->getHeigth();
    int x = getX();
    int y = getY();
    width = (std::min)(width, canvasWidth - x);
    height = (std::min)(height, canvasHeight - y);
    return MovableElement::resize(width, height);
}

namespace {
float GetCropLabelFontSize(const Canvas& canvas) {
    // The label uses the same device-pixel font size in both rendering paths.
    constexpr float FONT_SIZE = 16.0f;
    return FONT_SIZE * canvas.getDpi().second;
}
}

RECT Crop::getPaintBoundingRect() {
    RECT rect = MovableElement::getPaintBoundingRect();
    if (canvas_->getZoomFactor() == 1) {
        // Allow room for the label on either side of the crop's upper-left corner.
        const float fontSize = GetCropLabelFontSize(*canvas_);
        InflateRect(&rect, static_cast<int>(std::ceil(14 * fontSize)), static_cast<int>(std::ceil(3 * fontSize)));
    }
    return rect;
}

CropOverlay::CropOverlay(Canvas* canvas, int startX, int startY, int endX, int endY) :
    MovableElement(canvas, std::make_unique<OptionList>(DrawingToolType::dtCrop, "Overlay")) {
    startPoint_.x = startX;
    startPoint_.y = startY;
    endPoint_.x = endX;
    endPoint_.y = endY;
    using namespace Gdiplus;
    FontFamily ff(L"Segoe UI");
    font_ = std::make_unique<Font>(&ff, GetCropLabelFontSize(*canvas), FontStyleBold, UnitPixel);
}

void CropOverlay::render(Painter* gr) {
    using namespace Gdiplus;
    SolidBrush brush(Gdiplus::Color(120, 0, 0, 0));

    std::vector<MovableElement*> crops;
    canvas_->getElementsByType(ElementType::etCrop, crops);
    const SIZE size = canvas_->getZoomedSize();
    const Rect rc(0, 0, size.cx, size.cy);
    Region shade(rc.X, rc.Y, rc.Width, rc.Height);

    for (auto* crop : crops) {
        const POINT topLeft = canvas_->imageToZoomed({ crop->getX(), crop->getY() });
        const POINT bottomRight
            = canvas_->imageToZoomed({ crop->getX() + crop->getWidth(), crop->getY() + crop->getHeight() });
        shade = shade.subtracted(Region(topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y));
    }

    Gdiplus::Region oldRegion;
    gr->GetClip(&oldRegion);
    gr->SetClip(shade.toNativeRegion().get(), Gdiplus::CombineModeIntersect);
    SmoothingMode prevSmoothingMode = gr->GetSmoothingMode();
    PixelOffsetMode oldPOM = gr->GetPixelOffsetMode();
    gr->SetPixelOffsetMode(PixelOffsetModeHalf);
    gr->SetSmoothingMode(SmoothingModeNone);

    gr->FillRectangle(&brush, rc.X, rc.Y, rc.Width, rc.Height);
    gr->SetClip(&oldRegion);
    gr->SetSmoothingMode(prevSmoothingMode);
    gr->SetPixelOffsetMode(oldPOM);

    if (crops.empty()) {
        return;
    }

    auto* crop = crops.back();
    const POINT anchor = canvas_->imageToZoomed({ crop->getX(), crop->getY() });
    CString text;
    text.Format(_T("%d \u00D7 %d"), crop->getWidth(), crop->getHeight());

    const auto oldTextHint = gr->GetTextRenderingHint();
    gr->SetTextRenderingHint(TextRenderingHintAntiAlias);
    RectF textBounds;
    gr->MeasureString(text, -1, font_.get(), PointF(0, 0), &textBounds);

    const float scale = canvas_->getDpi().second;
    const int paddingX = std::lround(7 * scale);
    const int paddingY = std::lround(3 * scale);
    const int gap = std::lround(9 * scale);
    const int width = static_cast<int>(std::ceil(textBounds.Width)) + 2 * paddingX;
    const int height = static_cast<int>(std::ceil(textBounds.Height)) + 2 * paddingY;
    const auto position = [gap](int origin, int extent, int limit) {
        if (origin >= extent + gap)
            return origin - extent - gap;
        return std::min(origin + gap, std::max(0, limit - extent));
    };
    const Rect label(position(anchor.x, width, size.cx), position(anchor.y, height, size.cy), width, height);

    SolidBrush backgroundBrush(Color(210, 26, 30, 36));
    SolidBrush textBrush(Color(255, 255, 255, 255));
    gr->SetSmoothingMode(SmoothingModeAntiAlias);
    ImageUtils::DrawRoundedRectangle(gr, label, std::lround(14 * scale), nullptr, &backgroundBrush);
    gr->SetSmoothingMode(prevSmoothingMode);
    gr->DrawString(text, -1, font_.get(), PointF(label.X + paddingX - textBounds.X, label.Y + paddingY - textBounds.Y),
                   &textBrush);
    gr->SetTextRenderingHint(oldTextHint);
}

// Rectangle
//
Rectangle::Rectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY,
                     bool filled) : MovableElement(canvas, std::move(options)) {
    startPoint_.x = startX;
    startPoint_.y = startY;
    endPoint_.x = endX;
    endPoint_.y = endY;
    drawDashedRectangle_ = false;
    filled_ = filled;
}

void Rectangle::render(Painter* gr) {
    using namespace Gdiplus;
    if (!gr) {
        return;
    }
    SmoothingMode prevSmoothingMode = gr->GetSmoothingMode();
    gr->SetSmoothingMode(SmoothingModeNone);
    Gdiplus::Pen pen(color_, static_cast<REAL>(penSize_));
    int x = getX() + penSize_ / 2 /*-(1-penSize_%2)*/;
    int y = getY() + penSize_ / 2 /*-(1-penSize_%2)*/;
    int width = getWidth() - penSize_;
    int height = getHeight() - penSize_;
    if (filled_) {
        SolidBrush br(backgroundColor_);
        gr->FillRectangle(&br, x, y, width, height);
    }
    if (drawBorder_) {
        gr->DrawRectangle(&pen, x, y, width, height);
    }
    gr->SetSmoothingMode(prevSmoothingMode);
}

void Rectangle::getAffectedSegments(AffectedSegments* segments) {
    int x = getX();
    int y = getY();
    int width = getWidth();
    int height = getHeight();

    // segments->markRect( x, y, width, height );
    segments->markRect(x, y, width, penSize_); // top
    segments->markRect(x, y, penSize_, height); // left
    segments->markRect(x, y + height - penSize_, width, penSize_); // bottom
    segments->markRect(x + width - penSize_, y, penSize_, height); // right*/
}

bool Rectangle::isItemAtPos(int x, int y) {
    if (filled_) {
        return MovableElement::isItemAtPos(x, y);
    }
    int elementX = getX();
    int elementY = getY();
    int elementWidth = getWidth();
    int elementHeight = getHeight();
    int selectRadius = std::max<int>(kSelectRadius, penSize_);
    return (((x >= elementX - selectRadius && x <= elementX + selectRadius)
                || (x >= elementX + elementWidth - selectRadius && x <= elementX + elementWidth + selectRadius))
            && y >= elementY - selectRadius && y <= elementY + elementHeight + selectRadius)

        || (((y >= elementY - selectRadius && y <= elementY + selectRadius)
                || (y >= elementY + elementHeight - selectRadius && y <= elementY + elementHeight + selectRadius))

            && x >= elementX - selectRadius && x <= elementX + elementWidth + selectRadius);
}

RECT Rectangle::getPaintBoundingRect() {
    RECT rc = MovableElement::getPaintBoundingRect();
    /*rc.left -= penSize_;
    rc.top -= penSize_;
    rc.right += penSize_;
    rc.bottom+= penSize_;*/
    return rc;
}

ImageEditor::ElementType Rectangle::getType() const {
    return ElementType::etRectangle;
}

Arrow::Arrow(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY) :
    Line(canvas, std::move(options), startX, startY, endX, endY),
    mode_(static_cast<ArrowMode>(options_->get<int>(OptionId::ARROW))) {
}

void Arrow::applyOption(OptionId id, DWORD fontMask, bool restoring) {
    Line::applyOption(id, fontMask, restoring);
    if (id == OptionId::ARROW)
        mode_ = static_cast<ArrowMode>(options_->get<int>(id));
}

void Arrow::render(Painter* gr) {
    using namespace Gdiplus;
    render(gr, color_, penSize_, startPoint_, endPoint_, mode_);
}

void Arrow::render(Painter* gr, Gdiplus::Color color, int penSize, POINT startPoint, POINT endPoint, ArrowMode mode) {
    using namespace Gdiplus;

    Gdiplus::Pen pen(/* color_*/ color, REAL(penSize));
    if (mode == ArrowMode::Mode1) {
        AdjustableArrowCap cap1(5, 3, true);
        cap1.SetBaseCap(LineCapTriangle);
        cap1.SetStrokeJoin(LineJoinRound);

        // pen.SetStartCap(LineCapRound);
        pen.SetCustomEndCap(&cap1);

        gr->DrawLine(&pen, startPoint.x, startPoint.y, endPoint.x, endPoint.y);
    } else {
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        gr->DrawLine(&pen, startPoint.x, startPoint.y, endPoint.x, endPoint.y);
        Gdiplus::Pen pen2(color, REAL(penSize));

        int head_length = penSize * 6;
        int head_width = penSize * 4;
        const auto dx = static_cast<float>(endPoint.x - startPoint.x);
        const auto dy = static_cast<float>(endPoint.y - startPoint.y);
        const auto length = std::sqrt(dx * dx + dy * dy);
        if (head_length < 1 || length < head_length / 2.0)
            return;
        // ux,uy is a unit vector parallel to the line.
        const auto ux = dx / length;
        const auto uy = dy / length;

        // vx,vy is a unit vector perpendicular to ux,uy
        const auto vx = -uy;
        const auto vy = ux;

        const auto half_width = 0.5f * head_width;
        Point p1{ int(round(endPoint.x - head_length * ux + half_width * vx)),
                  int(round(endPoint.y - head_length * uy + half_width * vy)) };

        Point p2{ int(round(endPoint.x - head_length * ux - half_width * vx)),
                  int(round(endPoint.y - head_length * uy - half_width * vy)) };

        pen2.SetEndCap(LineCapRound);
        pen2.SetStartCap(LineCapRound);
        gr->DrawLine(&pen2, endPoint.x, endPoint.y, p1.X, p1.Y);
        gr->DrawLine(&pen2, endPoint.x, endPoint.y, p2.X, p2.Y);
    }
}

RECT Arrow::getPaintBoundingRect() {
    RECT res = MovableElement::getPaintBoundingRect();
    res.left -= penSize_ * 2;
    res.top -= penSize_ * 2;
    res.bottom += penSize_ * 2;
    res.right += penSize_ * 2;
    return res;
}

ImageEditor::ElementType Arrow::getType() const {
    return ElementType::etArrow;
}

Selection::Selection(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY) :
    MovableElement(canvas, std::move(options)) {
}

void Selection::render(Painter* gr) {
}

ImageEditor::ElementType Selection::getType() const {
    return ElementType::etSelection;
}

void Selection::createGrips() {
    throw std::logic_error("The method or operation is not implemented.");
}

FilledRectangle::FilledRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX,
                                 int endY) : Rectangle(canvas, std::move(options), startX, startY, endX, endY, true) {
}

ElementType FilledRectangle::getType() const {
    return ElementType::etFilledRectangle;
}

BlurringRectangle::BlurringRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY,
                                     int endX, int endY, bool pixelate) : MovableElement(canvas, std::move(options)) {
    blurRadius_ = options_->get<float>(OptionId::BLUR);
    pixelate_ = pixelate;
    invertSelection_ = options_->get<bool>(OptionId::INVERT);
}

BlurringRectangle::~BlurringRectangle() = default;

void BlurringRectangle::setBlurRadius(float radius) {
    blurRadius_ = radius;
}

void BlurringRectangle::setInvertSelection(bool invert) {
    invertSelection_ = invert;
}

bool BlurringRectangle::getInvertSelection() const {
    return invertSelection_;
}

float BlurringRectangle::getBlurRadius() const {
    return blurRadius_;
}

RECT BlurringRectangle::getPaintBoundingRect() {
    if (invertSelection_) {
        return { 0, 0, canvas_->getWidth(), canvas_->getHeigth() };
    }
    return MovableElement::getPaintBoundingRect();
}

void BlurringRectangle::applyOption(OptionId id, DWORD fontMask, bool restoring) {
    MovableElement::applyOption(id, fontMask, restoring);
    if (id == OptionId::BLUR)
        setBlurRadius(options_->get<float>(id));
    if (id == OptionId::INVERT)
        setInvertSelection(options_->get<bool>(id));
}

void BlurringRectangle::render(Painter* gr) {
    drawDashedRectangle_ = isSelected();
    using namespace Gdiplus;
    Bitmap* background = canvas_->getBufferBitmap();
    drawDashedRectangle_ = isMoving_;
    Rect currentRenderingRect = canvas_->currentRenderingRect();
    Rect canvasRect(0, 0, canvas_->getWidth(), canvas_->getHeigth());
    Rect elRect(getX(), getY(), getWidth(), getHeight());
    if (!invertSelection_) {
        elRect.Intersect(currentRenderingRect);
    }
    elRect.Intersect(canvasRect);
    if (elRect.Width < 1 || elRect.Height < 1) {
        return;
    }
    // Optimization: do not apply blur while moving or resizing, can hang on slow CPUs
    if (!isMoving_ /* && !canvas_->manipulationStarted()*/) {
        Rect excludeRect = invertSelection_ ? elRect : Rect();
        Rect applyRect = invertSelection_ ? canvasRect : elRect;
        if (pixelate_) {
            ImageUtils::ApplyPixelateEffect(background, applyRect.X, applyRect.Y, applyRect.Width, applyRect.Height,
                                            int(blurRadius_ * 4.0 /*BLUR_RADIUS_PRECISION*/), excludeRect);
        } else {
#if GDIPVER >= 0x0110
            Blur blur;
            BlurParams blurParams { };
            blurParams.radius = blurRadius_ * 3;
            blur.SetParameters(&blurParams);
            Matrix matrix;
            RectF sourceRect(applyRect.X, applyRect.Y, applyRect.Width, applyRect.Height);
            const auto state = gr->Save();
            if (invertSelection_) {
                gr->ExcludeClip(excludeRect);
            }
            gr->DrawImage(background, &sourceRect, &matrix, &blur, 0, Gdiplus::UnitPixel);
            gr->Restore(state);
#else
            ImageUtils::ApplyGaussianBlur(background, applyRect.X, applyRect.Y, applyRect.Width, applyRect.Height,
                                          blurRadius_, excludeRect);
#endif
        }
    }
}

ImageEditor::ElementType BlurringRectangle::getType() const {
    return ElementType::etBlurringRectangle;
}


PixelateRectangle::PixelateRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY,
                                     int endX, int endY) :
    BlurringRectangle(canvas, std::move(options), startX, startY, endX, endY, true) {
}

ElementType PixelateRectangle::getType() const {
    return ElementType::etPixelateRectangle;
}


RoundedRectangle::RoundedRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY,
                                   int endX, int endY, bool filled /*= false */) :
    Rectangle(canvas, std::move(options), startX, startY, endX, endY, filled) {
}

void RoundedRectangle::render(Painter* gr) {
    using namespace Gdiplus;
    Gdiplus::Pen pen(color_, static_cast<REAL>(penSize_));
    int x = getX() + penSize_ / 2 /*- (1-penSize_%2)*/;
    int y = getY() + penSize_ / 2 /*- (1-penSize_%2)*/;
    int width = max(getWidth() - penSize_, 1);
    int height = max(getHeight() - penSize_, 1);
    SolidBrush br(backgroundColor_);

    Region rgn(max(getX(), 0), max(0, getY()), getWidth(), getHeight());

    gr->SetClip(rgn.toNativeRegion().get(),
                Gdiplus::CombineModeIntersect); // the drawed ellipse can exceed in some cases the bounding rectangle,
    // setting the clip
    ImageUtils::DrawRoundedRectangle(gr, Rect(x, y, width, height), roundingRadius_ * 2, drawBorder_ ? &pen : nullptr,
                                     filled_ ? &br : 0);
    gr->SetClip(canvas_->currentRenderingRect()); // restoring clip
}

ElementType RoundedRectangle::getType() const {
    return ElementType::etRoundedRectangle;
}

FilledRoundedRectangle::FilledRoundedRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX,
                                               int startY, int endX, int endY) :
    RoundedRectangle(canvas, std::move(options), startX, startY, endX, endY, true) {
}

ElementType FilledRoundedRectangle::getType() const {
    return ElementType::etFilledRoundedRectangle;
}

Ellipse::Ellipse(Canvas* canvas, std::unique_ptr<OptionList> options, bool filled /*= false */) :
    MovableElement(canvas, std::move(options)) {
    filled_ = filled;
}

void Ellipse::render(Painter* gr) {
    using namespace Gdiplus;
    Pen pen(color_, static_cast<REAL>(penSize_));
    int x = getX() + penSize_ / 2 /*- (1-penSize_%2)*/;
    int y = getY() + penSize_ / 2 /*- (1-penSize_%2)*/;
    int width = getWidth() - penSize_;
    int height = getHeight() - penSize_;
    SolidBrush br(backgroundColor_);
    Region rgn(max(getX(), 0), max(0, getY()), getWidth(), getHeight());
    gr->SetClip(rgn.toNativeRegion().get(), Gdiplus::CombineModeIntersect);

    if (filled_) {
        gr->FillEllipse(&br, x, y, width, height);
    }
    if (getDrawBorder()) {
        gr->DrawEllipse(&pen, x, y, width, height);
    }
    gr->SetClip(canvas_->currentRenderingRect()); // restoring clip
}

bool Ellipse::containsPoint(Gdiplus::Rect ellipse, const Gdiplus::Point& location) {
    using namespace Gdiplus;
    Point center(ellipse.GetLeft() + (ellipse.Width / 2), ellipse.GetTop() + (ellipse.Height / 2));

    double _xRadius = ellipse.Width / 2.0;
    double _yRadius = ellipse.Height / 2.0;


    if (_xRadius <= 0.0 || _yRadius <= 0.0)
        return false;
    /* This is a more general form of the circle equation
     *
     * X^2/a^2 + Y^2/b^2 <= 1
     */

    Point normalized(location.X - center.X, location.Y - center.Y);

    return ((double)(normalized.X * normalized.X) / (_xRadius * _xRadius))
        + ((double)(normalized.Y * normalized.Y) / (_yRadius * _yRadius))
        <= 1.0;
}


void Ellipse::createGrips() {
    grips_.resize(8);
    MovableElement::createGrips();
    // btBottomRight, btBottom,  btBottomLeft,  btRight,  btLeft,  btTopLeft, btTop, btTopRight,
    // Removing unnecessary grips in reverse order
    grips_.erase(grips_.begin() + static_cast<int>(BoundaryType::btTopRight));
    grips_.erase(grips_.begin() + static_cast<int>(BoundaryType::btTopLeft));
    grips_.erase(grips_.begin() + static_cast<int>(BoundaryType::btBottomLeft));
    grips_.erase(grips_.begin() + static_cast<int>(BoundaryType::btBottomRight));
}

RECT Ellipse::getPaintBoundingRect() {
    RECT rc = MovableElement::getPaintBoundingRect();
    int width = getWidth();
    int height = getHeight();
    if (width < penSize_ * 2 || height < penSize_ * 2) {
        rc.left -= penSize_;
        rc.right += penSize_;
        rc.top -= penSize_;
        rc.bottom += penSize_;
    }
    return rc;
}

ImageEditor::ElementType Ellipse::getType() const {
    return ElementType::etEllipse;
}

bool Ellipse::isItemAtPos(int x, int y) {
    using namespace Gdiplus;
    int elX = getX();
    int elY = getY();
    int width = getWidth();
    int height = getHeight();
    int selectRadius = std::max<int>(penSize_, kSelectRadius);
    if (filled_) {
        return containsPoint(Rect(elX, elY, width, height), Point(x, y));
    } else {
        return containsPoint(
                Rect(elX - selectRadius, elY - selectRadius, width + selectRadius * 2, height + selectRadius * 2),
                Point(x, y))
            && !containsPoint(
                Rect(elX + selectRadius, elY + selectRadius, width - selectRadius * 2, height - selectRadius * 2),
                Point(x, y));
    }
}

FilledEllipse::FilledEllipse(Canvas* canvas, std::unique_ptr<OptionList> options) :
    Ellipse(canvas, std::move(options), true) {
}

ImageEditor::ElementType FilledEllipse::getType() const {
    return ElementType::etFilledEllipse;
}

StepNumber::StepNumber(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY,
                       int number) : MovableElement(canvas, std::move(options)) {
    using namespace Gdiplus;
    number_ = number;
    fontSize_ = options_->get<int>(OptionId::STEP_SIZE);
    int radius = recalcRadius();

    startPoint_.x = startX - radius;
    startPoint_.y = startY - radius;
    endPoint_.x = startX + radius;
    endPoint_.y = startY + radius;
    drawDashedRectangle_ = true;
    drawDashedRectangleWhenSelected_ = true;
}

void StepNumber::applyOption(OptionId id, DWORD fontMask, bool restoring) {
    MovableElement::applyOption(id, fontMask, restoring);
    if (id == OptionId::STEP_SIZE)
        setFontSize(options_->get<int>(id));
}

void StepNumber::render(Painter* gr) {
    using namespace Gdiplus;
    int x = getX();
    int y = getY();
    int width = getWidth();
    int height = getHeight();
    SolidBrush br(backgroundColor_);
    Region rgn(max(x, 0), max(0, y), width, height);
    gr->SetClip(rgn.toNativeRegion().get(), CombineModeIntersect);
    gr->FillEllipse(&br, x, y, width - 1, height - 1);
    SolidBrush textBrush(options_->get<Color>(OptionId::TEXT_COLOR));

    FontFamily ff(L"Arial");
    CString s;
    s.Format(L"%d", number_);

    // Center the visible digits in the painted ellipse, excluding the font's line spacing.
    const REAL emSize = fontSize_ * gr->GetDpiY() / 72.0f;
    GraphicsPath digits;
    digits.AddString(s, -1, &ff, FontStyleBold, emSize, PointF(0, 0), StringFormat::GenericTypographic());
    RectF bounds;
    digits.GetBounds(&bounds);
    Matrix offset;
    offset.Translate(x + (width - 1 - bounds.Width) / 2.0f - bounds.X,
                     y + (height - 1 - bounds.Height) / 2.0f - bounds.Y);
    digits.Transform(&offset);
    gr->FillPath(&textBrush, &digits);
    gr->SetClip(canvas_->currentRenderingRect()); // restoring clip
}

RECT StepNumber::getPaintBoundingRect() {
    return MovableElement::getPaintBoundingRect();
}

ElementType StepNumber::getType() const {
    return ElementType::etStepNumber;
}

int StepNumber::recalcRadius() {
    using namespace Gdiplus;
    Graphics* gr = canvas_->getGraphicsDevice();
    auto oldTextHint = gr->GetTextRenderingHint();
    gr->SetTextRenderingHint(TextRenderingHintAntiAlias);
    FontFamily ff(L"Arial");
    Font font(&ff, static_cast<REAL>(fontSize_), FontStyleBold);
    CString s;
    s.Format(L"%d", number_);
    RectF boundingBox;
    gr->MeasureString(s, -1, &font, PointF(static_cast<REAL>(startPoint_.x), static_cast<REAL>(startPoint_.y)),
                      &boundingBox);
    gr->SetTextRenderingHint(oldTextHint);
    int radius = static_cast<int>(std::max<>(boundingBox.Width, boundingBox.Height) / 2 + 6);
    return radius;
}

void StepNumber::setNumber(int number) {
    if (number_ != number) {
        number_ = number;
        int radius = recalcRadius();
        resize(radius * 2, radius * 2);
    }
}

bool StepNumber::isResizable() const {
    return false;
}

void StepNumber::setFontSize(int size) {
    if (fontSize_ != size) {
        fontSize_ = size;
        int radius = recalcRadius();
        resize(radius * 2, radius * 2);
    }
}

}
