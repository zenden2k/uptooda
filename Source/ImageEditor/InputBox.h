#ifndef IMAGEEDITOR_INPUTBOX_H
#define IMAGEEDITOR_INPUTBOX_H

#include <memory>

#include <boost/signals2.hpp>

#include "3rdpart/GdiPlusH.h"
#include "MovableElement.h"

namespace ImageEditor {
struct TextRenderCache {
    std::unique_ptr<Gdiplus::Bitmap> Text;
    std::unique_ptr<Gdiplus::Bitmap> Background;
    Gdiplus::Color BackgroundColor;
    UINT Dpi = 0;
};

class InputBox {
public:
    virtual ~InputBox() { };
    virtual void show(bool show) = 0;
    virtual void resize(int x, int y, int w, int h, std::vector<MovableElement::Grip> grips) = 0;
    virtual void render(Gdiplus::Graphics* graphics, Gdiplus::Bitmap* background, Gdiplus::Color bgColor,
                        Gdiplus::Rect layoutArea) = 0;
    virtual bool isVisible() = 0;
    virtual void invalidate() = 0;
    virtual void setWordWrap(bool enabled) = 0;
    virtual void setAutoVerticalScroll(bool enabled) = 0;
    virtual void setTextColor(Gdiplus::Color color) = 0;
    virtual void setFont(LOGFONT font, DWORD changeMask) = 0;
    virtual void setTextAlignment(WORD alignment) = 0;
    virtual WORD getTextAlignment() = 0;
    virtual void setRawText(const std::string& text) = 0;
    virtual void setHostWindow(HWND wnd) = 0;
    virtual std::string getRawText() = 0;
    virtual bool isEmpty() = 0;
    virtual bool setMouseCursor(POINT position) = 0;
    virtual std::unique_ptr<Gdiplus::Bitmap> prepareBackground(Gdiplus::Bitmap* source, const Gdiplus::Rect& rc) = 0;
    virtual LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam) = 0;
    boost::signals2::signal<void(LPCTSTR)> onTextChanged;
    boost::signals2::signal<void()> onEditCanceled;
    boost::signals2::signal<void()> onEditFinished;
    boost::signals2::signal<void(int, int)> onResized;
    boost::signals2::signal<void(int, int, LOGFONT, Gdiplus::Color)> onSelectionChanged;
};
}

#endif
