#ifndef AbstractDrawingTool_h_
#define AbstractDrawingTool_h_

#include "3rdpart/GdiPlusH.h"
#include "../DrawingElement.h"
#include "../MovableElement.h"

namespace ImageEditor {

class Canvas;

class AbstractDrawingTool {
public:
    AbstractDrawingTool(Canvas* canvas);
    virtual ~AbstractDrawingTool() = default;
    virtual bool handleClientMouseMessage(UINT, WPARAM, POINT, POINT) {
        return false;
    }
    virtual void beginDraw(int x, int y);
    virtual void continueDraw(int x, int y, DWORD flags) = 0;
    virtual void endDraw(int x, int y);
    virtual void render(Painter* gr) = 0;
    virtual void mouseDoubleClick(int x, int y);
    virtual CursorType getCursor(int x, int y);
    virtual void rightButtonClick(int x, int y);
    virtual void setPenSize(int size);
    void setOptions(const OptionList& options);
    virtual bool applyOperation();
    virtual bool cancelOperation();
protected:
    Canvas* canvas_;
    POINT startPoint_;
    POINT endPoint_;
    int penSize_;
    const OptionList* options_ = nullptr;
    Gdiplus::Color foregroundColor_;
};

}
#endif // AbstractDrawingTool_h_
