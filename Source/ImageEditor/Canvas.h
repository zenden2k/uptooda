#ifndef IMAGEEDITOR_CANVAS_H
#define IMAGEEDITOR_CANVAS_H

#include <memory>
#include <optional>
#include <stack>
#include <unordered_set>
#include <utility>
#include <vector>

#include <boost/signals2.hpp>

#include "3rdpart/GdiPlusH.h"
#include "Core/Utils/CoreTypes.h"
#include "ImageEditor/Gui/InputBoxControl.h"
#include "InputBox.h"
#include "MovableElement.h"
#include "MovableElements.h"

namespace ImageEditor {

class Document;
class AbstractDrawingTool;
class DrawingTool;
class TextElement;
class InputBoxControl;

class Canvas {
public:
    class Callback {
    public:
        virtual void updateView(Canvas* canvas, Gdiplus::Rect rect, bool fullRender) = 0;
        virtual void canvasSizeChanged() = 0;
        virtual POINT canvasZoomChanged(POINT scrollOffset) = 0;
        virtual ~Callback() = default;
    };

    enum class UndoHistoryItemType {
        uitDocumentChanged,
        uitElementAdded,
        uitElementRemoved,
        uitElementPositionChanged,
        uitTextChanged,
        uitCropApplied,
        uitMultipleChanges,
        OPTION_CHANGED
    };

    struct UndoHistoryItemElement {
        MovableElement* movableElement;
        size_t pos;
        POINT startPoint { };
        POINT endPoint { };
        OptionId Id { };
        OptionValue PreviousValue;
        std::optional<TextSnapshot> Text;

        UndoHistoryItemElement() {
            pos = 0;
            startPoint.x = -1;
            startPoint.y = -1;
            endPoint.x = -1;
            endPoint.y = -1;
            movableElement = nullptr;
        }
    };

    struct UndoHistoryItem {
        UndoHistoryItem() = default;
        DISALLOW_COPY_AND_ASSIGN(UndoHistoryItem);
        UndoHistoryItemType type;

        std::vector<UndoHistoryItemElement> elements;

        std::vector<std::unique_ptr<UndoHistoryItem>> changes;
    };

    Canvas(HWND parent, const OptionCollection& options, bool disableShadows);
    ~Canvas();
    void setDocument(Document* doc);
    void setSize(int x, int y);
    bool handleMouseMessage(UINT message, WPARAM wParam, POINT clientPoint, POINT scrollOffset);
    bool isDrawing() const;
    bool shadowsDisabled() const {
        return disableShadows_;
    }
    RECT drawingBounds() const;
    bool containsClientPoint(POINT point) const;
    POINT clientToImage(POINT point) const;
    POINT imageToClient(POINT point) const;
    POINT imageToZoomed(POINT point) const;
    TextElement* activeTextElement() const;

    Document* currentDocument() const;
    void render(HDC dc, const RECT& rect, POINT scrollOffset);
    void setCallback(Callback* callback);
    const OptionCollection& defaults() const {
        return defaults_;
    }
    const OptionList& activeOptions() const;
    void changeOption(OptionId id, const OptionValue& value, DWORD fontMask = 0);
    void beginOptionEdit();
    void endOptionEdit();
    int getPenSize() const;
    void setForegroundColor(Gdiplus::Color color);
    void setBackgroundColor(Gdiplus::Color color);
    AbstractDrawingTool* setDrawingToolType(DrawingToolType tool, bool notify = false);

    // This method is used by ColorPickerTool
    void setPreviousDrawingTool();

    AbstractDrawingTool* getCurrentDrawingTool() const;
    void addMovableElement(MovableElement* element);
    void deleteMovableElement(MovableElement* element);
    void cancelAddingMovableElement(MovableElement* element);
    // void deleteMovableElements(ElementType elementType);
    void getElementsByType(ElementType elementType, std::vector<MovableElement*>& out) const;
    void zoomBySteps(int steps, POINT anchor, POINT scrollOffset);
    Gdiplus::Bitmap* getBufferBitmap() const;
    Gdiplus::Bitmap& previewBitmap();
    void addUndoHistoryItem(std::unique_ptr<UndoHistoryItem> item);
    bool sampleImageColor(POINT imagePoint, Gdiplus::Color& color);
    std::shared_ptr<Gdiplus::Bitmap> getBitmapForExport();
    SIZE getExportBitmapSize() const;

    float getZoomFactor() const;
    SIZE getZoomedSize() const;
    MovableElement* getElementAtPosition(int x, int y, ElementType et = ElementType::etNone);
    int deleteElementsByType(ElementType elementType);
    void deleteAllElements();
    int getWidth() const;
    int getHeigth() const;
    CursorType getCursor() const;
    bool undo();
    bool undoItem(UndoHistoryItem& historyItem);
    void rotate(Gdiplus::RotateFlipType angle);
    InputBoxControl* attachInputBox(TextElement* textElement, const RECT& rect);
    void detachInputBox(TextElement* textElement);
    InputBoxControl* getInputBox() const;
    TextElement* getCurrentlyEditedTextElement() const;
    size_t unselectAllElements();
    bool unselectElement(MovableElement* element);
    HWND getRichEditControl() const;
    void updateView();
    void updateView(RECT boundingRect);
    bool addDrawingElementToDoc(DrawingElement* element);
    void beginDocDrawing();
    void endDocDrawing();
    int deleteSelectedElements();
    bool hasBlurRectangles() const;
    void showOverlay(bool show);
    void selectionChanged();
    Gdiplus::Rect currentRenderingRect() const;
    bool isDocumentModified() const;
    void setDocumentModified(bool modified);
    int getNextNumber();

    Gdiplus::Graphics* getGraphicsDevice() const;

    Gdiplus::Rect lastAppliedCrop() const;

    Gdiplus::Rect lastCrop() const;

    bool applyCurrentOperation();
    bool cancelCurrentOperation();

    bool hasElementOfType(ElementType type) const;

    void setCropOnExport(bool crop);
    bool getCropOnExport() const;

    void setDpi(float dpiX, float dpiY);
    std::pair<float, float> getDpi() const;

    void beginManipulation();
    void endManipulation();

    bool manipulationStarted() const;
    boost::signals2::signal<void(int, int, int, int)> onCropChanged;
    boost::signals2::signal<void(int, int, int, int)> onCropFinished;
    boost::signals2::signal<void(DrawingToolType)> onDrawingToolChanged;
    boost::signals2::signal<void()> onOptionsChanged;
    boost::signals2::signal<void()> onDrawingStateChanged;
    boost::signals2::signal<void(TextElement*)> onTextEditStarted;
    boost::signals2::signal<void(TextElement*)> onTextEditFinished;
    boost::signals2::signal<void()> onSelectionChanged;
    boost::signals2::signal<void()> onDocumentModified;

    friend class AbstractDrawingTool;
    friend class VectorElementTool;
    friend class PenTool;
    friend class BrushTool;
    friend class MoveAndResizeTool;
    friend class CropTool;
    RECT getImageSelectionBounds(POINT zoomedStart, POINT zoomedEnd) const;
    void setScrollOffset(POINT offset);

private:
    bool forwardTextMouse(UINT message, WPARAM wParam, POINT imagePoint);
    void setZoomFactor(float zoomFactor, POINT anchor, POINT scrollOffset);
    void createDoubleBuffer();
    void setCursor(CursorType cursor);
    void setDraggingElement(bool dragging);
    void renderInBuffer(Gdiplus::Rect rc, bool forExport = false);
    bool blitBitmap(HDC dc, const RECT& visibleRect, POINT scrollOffset) const;
    void renderOverlays(Painter* graphics);
    void recalcStepNumbers();
    void applyCrop(Crop* cropElement);

    std::shared_ptr<Gdiplus::Bitmap> buffer_;
    Document* doc_;
    std::unique_ptr<Gdiplus::Graphics> bufferedGr_;
    OptionCollection defaults_;
    const bool disableShadows_;
    MovableElement* selectedElement() const;
    void elementOptionChanged(MovableElement* element, const AbstractOption& option, const OptionValue& previous,
                              DWORD fontMask);
    void updateToolOptions();
    std::unique_ptr<UndoHistoryItem> pendingEdit_;
    bool editingOption_ = false;
    int canvasWidth_, canvasHeight_;
    bool isDocumentModified_;
    Callback* callback_;
    DrawingToolType drawingToolType_;
    DrawingToolType previousDrawingTool_;
    AbstractDrawingTool* currentDrawingTool_;
    std::vector<MovableElement*> elementsOnCanvas_;
    CursorType currentCursor_;
    CropOverlay* overlay_;
    MovableElement* selection_;
    bool showOverlay_;
    float zoomFactor_;
    int zoomWheelDelta_ = 0;
    POINT mouseClientPoint_ { };
    bool draggingElement_ = false;
    std::unordered_set<MovableElement*> hiddenShadows_;
    bool mouseDown_ = false;
    RECT strokeBounds_ { };
    bool textMouseCaptured_ = false;
    std::unique_ptr<InputBoxControl> inputBox_;
    TextElement* inputBoxOwner_ = nullptr;
    Gdiplus::Rect currentRenderingRect_;
    std::stack<std::unique_ptr<UndoHistoryItem>> undoHistory_;
    std::vector<MovableElement*> elementsToDelete_;
    bool canvasChanged_;
    bool fullRender_;
    int blurRectanglesCount_;
    int nextNumber_;
    Gdiplus::Rect updatedRect_;
    POINT scrollOffset_;

    HWND parentWindow_;
    Gdiplus::Rect lastAppliedCrop_;
    bool cropOnExport_;
    float dpiX_;
    float dpiY_;
    bool manipulationStarted_;
};

}

#endif
