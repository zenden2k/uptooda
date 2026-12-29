#ifndef IMAGEEDITOR_SPEECHBALLOON_H
#define IMAGEEDITOR_SPEECHBALLOON_H

#include "MovableElements.h"

namespace ImageEditor {

class SpeechBalloon : public TextElement {
public:
    void applyOption(OptionId id, DWORD fontMask, bool restoring) override;
    SpeechBalloon(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY);

    void render(Painter* gr) override;
    void resize(int width, int height) override;
    void setPenSize(int penSize) override;
    ElementType getType() const override;
    Gdiplus::Rect getInputBoxRect() override;
    SpeechBalloonShape getShape() const;
    void setShape(SpeechBalloonShape shape, bool fitToInput = true);

protected:
    void onControlResized(int width, int height) override;

private:
    void renderShape(Painter* graphics) override;
    enum class TailSide { LEFT, TOP, RIGHT, BOTTOM };

    struct Geometry {
        Gdiplus::Rect BubbleRect;
        Gdiplus::Point TailTip;
        Gdiplus::Point TailBaseStart;
        Gdiplus::Point TailBaseEnd;
        int TailBaseHalfWidth;
        Gdiplus::REAL TailLengthWidthScale;
        TailSide Side;
    };

    int getBorderWidth() const;
    Geometry getGeometry(int inset);
    Gdiplus::Size getInputSize() const;
    Gdiplus::Size getBodySize(int contentInset) const;
    void expandToFitInput(int& width, int& height) const;
    static void addEllipsePath(Gdiplus::GraphicsPath& path, const Geometry& geometry);
    static void addRoundedRectanglePath(Gdiplus::GraphicsPath& path, const Geometry& geometry, int radius);

    SpeechBalloonShape shape_;

    DISALLOW_COPY_AND_ASSIGN(SpeechBalloon);
};
}

#endif
