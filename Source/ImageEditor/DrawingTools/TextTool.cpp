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

#include "TextTool.h"

#include "../Canvas.h"
#include "../Document.h"
#include "../MovableElements.h"
#include "3rdpart/GdiPlusH.h"

namespace ImageEditor {

TextTool::TextTool(Canvas* canvas, ElementType elementType) : MoveAndResizeTool(canvas, elementType) { }

void TextTool::beginDraw(int x, int y) {
    allowCreatingElements_ = true;
    auto* textEl = dynamic_cast<TextElement*>(currentElement_);
    if (textEl && textEl->getInputBox() && textEl->getInputBox()->isVisible()) {
        allowCreatingElements_ = false;
    }
    MoveAndResizeTool::beginDraw(x, y);
    allowCreatingElements_ = true;
    if (auto* textElement = dynamic_cast<TextElement*>(currentElement_)) {
        textElement->beginEdit();
    }
}

void TextTool::continueDraw(int x, int y, DWORD flags) { MoveAndResizeTool::continueDraw(x, y, flags); }

void TextTool::endDraw(int x, int y) {
    if (!currentElement_) {
        return;
    }

    int width = currentElement_->getWidth();
    int height = currentElement_->getHeight();
    const bool isSpeechBalloon = currentElement_->getType() == ElementType::etSpeechBalloon;
    const int minWidth = isSpeechBalloon ? 180 : 150;
    const int minHeight = isSpeechBalloon ? 50 : 30;
    if (elementJustCreated_ && width < minWidth) {
        width = minWidth;
    }

    if (elementJustCreated_ && height < minHeight) {
        height = minHeight;
    }
    currentElement_->resize(width, height);
    auto* textElement = dynamic_cast<TextElement*>(currentElement_);
    if (!textElement) {
        return;
    }
    if (elementJustCreated_) {
        textElement->setColor(foregroundColor_);
    }
    if (!textElement->isSelected()) {
        textElement->setSelected(true);
        canvas_->selectionChanged();
    }
    textElement->beginEdit();
    textElement->setDrawDashedRectangle(false);
    canvas_->updateView(textElement->getPaintBoundingRect());
}

void TextTool::render(Painter* gr) { }

CursorType TextTool::getCursor(int x, int y) {
    CursorType ct = MoveAndResizeTool::getCursor(x, y);
    auto* textElement = dynamic_cast<TextElement*>(canvas_->getElementAtPosition(x, y));

    auto inputBox = textElement ? textElement->getInputBox() : nullptr;
    const Gdiplus::Rect inputRect = textElement ? textElement->getInputBoxRect() : Gdiplus::Rect();
    const bool inputBoxUnderCursor = textElement && inputBox && inputBox->isVisible() && textElement->isSelected() && x >= inputRect.X
        && x < inputRect.GetRight() && y >= inputRect.Y && y < inputRect.GetBottom();

    if (inputBoxUnderCursor) {
        return CursorType::ctEdit;
    }

    if (!textElement && elementType_ == ElementType::etSpeechBalloon) {
        ct = CursorType::ctCross;
    }

    /*if ((ct == CursorType::ctDefault
         || (ct == CursorType::ctMove && canvas_->getElementAtPosition(x, y) != currentElement_))
        && (!inputBox || !inputBox->isVisible())) {
        ct =  CursorType::ctEdit;
    }*/
    return ct;
}

}
