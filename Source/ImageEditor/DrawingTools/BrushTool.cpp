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

#include "BrushTool.h"

#include "../Canvas.h"
#include "../Document.h"

namespace ImageEditor {

BrushTool::BrushTool(Canvas* canvas, float opacity) : AbstractDrawingTool(canvas), opacity_(opacity) {
}

void BrushTool::beginDraw(int x, int y) {
    stroke_.emplace(foregroundColor_, penSize_, opacity_);
    segments_.clear();
    continueDraw(x, y, 0);
}

void BrushTool::continueDraw(int x, int y, DWORD flags) {
    if (!stroke_)
        return;

    horizontal_ = (flags & MK_CONTROL) != 0;
    const RECT dirty = stroke_->addPoint(x, y, horizontal_);
    const RECT bounds = { 0, 0, canvas_->getWidth(), canvas_->getHeigth() };
    RECT clipped;
    if (IntersectRect(&clipped, &dirty, &bounds)) {
        segments_.markRect(clipped);
        canvas_->updateView(clipped);
    }
}

void BrushTool::endDraw(int x, int y) {
    continueDraw(x, y, horizontal_ ? MK_CONTROL : 0);
    applyOperation();
}

bool BrushTool::applyOperation() {
    if (!stroke_)
        return false;

    // Preview the stroke on the canvas and blend it into the document only once.
    canvas_->beginDocDrawing();
    auto* document = canvas_->currentDocument();
    stroke_->draw(*document->getGraphicsObject());
    stroke_.reset();
    document->addAffectedSegments(segments_);
    canvas_->endDocDrawing();
    canvas_->updateView(canvas_->drawingBounds());
    return true;
}

void BrushTool::render(Painter* gr) {
    if (stroke_)
        stroke_->draw(*gr);
}

CursorType BrushTool::getCursor(int x, int y) {
    return CursorType::ctBrush;
}

}
