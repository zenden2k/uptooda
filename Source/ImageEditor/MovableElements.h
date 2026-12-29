#ifndef IMAGEEDITOR_MOVABLEELEMENTS_H
#define IMAGEEDITOR_MOVABLEELEMENTS_H

#include <memory>

#include "3rdpart/GdiPlusH.h"
#include "Core/Utils/CoreTypes.h"
#include "DrawingElement.h"
#include "InputBox.h"
#include "MovableElement.h"

namespace ImageEditor {
class Line : public MovableElement {
public:
    Line(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY);
    void render(Painter* gr) override;
    void setEndPoint(POINT endPoint) override;
    void getAffectedSegments(AffectedSegments* segments) override;
    void createGrips() override;
    bool isItemAtPos(int x, int y) override;
    ElementType getType() const override;
    DISALLOW_COPY_AND_ASSIGN(Line);
};

struct TextSnapshot {
    std::string RawText;
    Gdiplus::Size InputSize;
    LOGFONT Font { };
    Gdiplus::Color Color;
    WORD Alignment = PFA_LEFT;
    bool Empty = true;
};

class TextElement : public MovableElement {
    friend class Canvas;

public:
    void applyOption(OptionId id, DWORD fontMask, bool restoring) override;
    TextElement(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY,
                bool filled = false);
    void render(Painter* gr) override;
    void getAffectedSegments(AffectedSegments* segments) override;
    void resize(int width, int height) override;
    void setFont(LOGFONT font, DWORD changeMask);
    void setTextColor(Gdiplus::Color color);
    Gdiplus::Color getTextColor() const;
    void setTextAlignment(WORD alignment);
    WORD getTextAlignment() const;
    LOGFONT getFont() const;
    InputBox* getInputBox() const;
    bool hasRenderableText() const;
    ElementType getType() const override;
    void setSelected(bool selected) override;
    void beginEdit();
    TextSnapshot snapshot() const;
    void restoreSnapshot(const TextSnapshot& snapshot, POINT startPoint, POINT endPoint);
    void setColor(Gdiplus::Color color) override;
    bool isEmpty() const override;
    void setFillBackground(bool fill);
    bool getFillBackground() const;
    void setPos(int x, int y) override;
    bool move(int offsetX, int offsetY, bool checkBounds = true) override;
    void prepareBackground(Gdiplus::Bitmap* source);
    virtual Gdiplus::Rect getInputBoxRect();

protected:
    InputBox* inputBox_ = nullptr;
    LOGFONT font_ { };
    Gdiplus::Color textColor_;
    bool firstEdit_;
    bool fillBackground_;
    Gdiplus::Size measuredInputSize_;
    void renderText(Painter* graphics, const Gdiplus::Rect& layout);
    void storeText(bool saveToHistory);
    void updateAfterResize(const RECT& oldPaintRect);
    virtual void onControlResized(int w, int h);

private:
    void renderShape(Painter* graphics) override;
    void attachInputBox();
    void endEdit(bool saveToHistory);
    void onTextChanged(LPCTSTR text);
    void onEditCanceled();
    void onEditFinished();
    void applyTextColor();
    void onSelectionChanged(int min, int max, LOGFONT font, Gdiplus::Color color);
    std::vector<boost::signals2::scoped_connection> inputConnections_;
    std::string rawText_;
    std::string originalRawText_;
    POINT originalTextStartPoint_ { };
    POINT originalTextEndPoint_ { };
    Gdiplus::Size originalInputSize_;
    LOGFONT storedFont_ { };
    bool storedTextEmpty_ = true;
    WORD textAlignment_ = PFA_LEFT;
    TextRenderCache renderCache_;
    std::unique_ptr<Gdiplus::Bitmap> backgroundBitmap_;
    DISALLOW_COPY_AND_ASSIGN(TextElement);
};

class Crop : public MovableElement {
public:
    Crop(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY);
    void render(Painter* gr) override;
    void getAffectedSegments(AffectedSegments* segments) override;
    ElementType getType() const override;
    void setPos(int x, int y) override;
    bool move(int offsetX, int offsetY, bool checkBounds) override;
    void resize(int width, int height) override;
    RECT getPaintBoundingRect() override;
    DISALLOW_COPY_AND_ASSIGN(Crop);
};

class CropOverlay : public MovableElement {
public:
    CropOverlay(Canvas* canvas, int startX, int startY, int endX, int endY);
    void render(Painter* gr) override;
    DISALLOW_COPY_AND_ASSIGN(CropOverlay);

private:
    std::unique_ptr<Gdiplus::Font> font_;
};

class BlurringRectangle : public MovableElement {
public:
    void applyOption(OptionId id, DWORD fontMask, bool restoring) override;
    BlurringRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY,
                      bool pixelate = false);
    ~BlurringRectangle() override;
    void setBlurRadius(float radius);
    float getBlurRadius() const;
    void render(Painter* gr) override;
    ElementType getType() const override;
    void setInvertSelection(bool invert);
    bool getInvertSelection() const;
    RECT getPaintBoundingRect() override;

protected:
    float blurRadius_;
    bool pixelate_;
    bool invertSelection_;
    DISALLOW_COPY_AND_ASSIGN(BlurringRectangle);
};

class PixelateRectangle : public BlurringRectangle {
public:
    PixelateRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY);
    ElementType getType() const override;

protected:
    DISALLOW_COPY_AND_ASSIGN(PixelateRectangle);
};

class Rectangle : public MovableElement {
public:
    Rectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY,
              bool filled = false);
    void render(Painter* gr) override;
    void getAffectedSegments(AffectedSegments* segments) override;
    bool isItemAtPos(int x, int y) override;
    RECT getPaintBoundingRect() override;

    ElementType getType() const override;

protected:
    bool filled_;
    DISALLOW_COPY_AND_ASSIGN(Rectangle);
};

class FilledRectangle : public Rectangle {
public:
    FilledRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY);
    ElementType getType() const override;
    DISALLOW_COPY_AND_ASSIGN(FilledRectangle);
};

class RoundedRectangle : public Rectangle {
public:
    RoundedRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY,
                     bool filled = false);
    void render(Painter* gr) override;
    ElementType getType() const override;
    DISALLOW_COPY_AND_ASSIGN(RoundedRectangle);
};

class FilledRoundedRectangle : public RoundedRectangle {
public:
    FilledRoundedRectangle(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX,
                           int endY);
    ElementType getType() const override;
    DISALLOW_COPY_AND_ASSIGN(FilledRoundedRectangle);
};

class Arrow : public Line {
public:
    void applyOption(OptionId id, DWORD fontMask, bool restoring) override;
    enum class ArrowMode { Mode1, Mode2 };

    Arrow(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY);
    void render(Painter* gr) override;
    RECT getPaintBoundingRect() override;
    ElementType getType() const override;
    static void render(Painter* gr, Gdiplus::Color color, int penSize, POINT startPoint, POINT endPoint,
                       ArrowMode mode);
    DISALLOW_COPY_AND_ASSIGN(Arrow);

protected:
    ArrowMode mode_;
};

class Ellipse : public MovableElement {
public:
    explicit Ellipse(Canvas* canvas, std::unique_ptr<OptionList> options, bool filled = false);
    void render(Painter* gr) override;
    bool isItemAtPos(int x, int y) override;
    ElementType getType() const override;
    RECT getPaintBoundingRect() override;

protected:
    bool filled_;
    static bool containsPoint(Gdiplus::Rect ellipse, const Gdiplus::Point& location);
    void createGrips() override;
    DISALLOW_COPY_AND_ASSIGN(Ellipse);
};

class FilledEllipse : public Ellipse {
public:
    explicit FilledEllipse(Canvas* canvas, std::unique_ptr<OptionList> options);
    ElementType getType() const override;
    DISALLOW_COPY_AND_ASSIGN(FilledEllipse);
};

class Selection : public MovableElement {
public:
    Selection(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY);
    void render(Painter* gr) override;
    ElementType getType() const override;
    void createGrips() override;
    DISALLOW_COPY_AND_ASSIGN(Selection);
};

class StepNumber : public MovableElement {
public:
    void applyOption(OptionId id, DWORD fontMask, bool restoring) override;
    StepNumber(Canvas* canvas, std::unique_ptr<OptionList> options, int startX, int startY, int endX, int endY,
               int number);
    void setFontSize(int size);
    void render(Painter* gr) override;
    RECT getPaintBoundingRect() override;
    void setNumber(int number);
    bool isResizable() const override;

    ElementType getType() const override;

protected:
    int number_;
    int fontSize_;
    int recalcRadius();
    DISALLOW_COPY_AND_ASSIGN(StepNumber);
};

}

#endif
