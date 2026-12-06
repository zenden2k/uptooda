#ifndef IMAGEEDITOR_BASICTYPES_H
#define IMAGEEDITOR_BASICTYPES_H

#ifdef QT_VERSION
#define IMAGEEDITOR_QT
#else
#define IMAGEEDITOR_GDIPLUS
#include "3rdpart/GdiPlusH.h"
#endif

#ifndef _WIN32
struct POINT {
    int x;
    int y;
};

struct RECT {
    int left;
    int top;
    int right;
    int bottom;
};
#endif

namespace ImageEditor {
#ifdef IMAGEEDITOR_GDIPLUS
typedef Gdiplus::Graphics Painter;
#endif
enum class ElementType {
    etUnknown,
    etNone,
    etCrop,
    etArrow,
    etLine,
    etRectangle,
    etFilledRectangle,
    etText,
    etSpeechBalloon,
    etSelection,
    etBlurringRectangle,
    etPixelateRectangle,
    etRoundedRectangle,
    etEllipse,
    etFilledRoundedRectangle,
    etFilledEllipse,
    etStepNumber
};

inline bool IsTextElementType(ElementType type) {
    return type == ElementType::etText || type == ElementType::etSpeechBalloon;
}

enum class SpeechBalloonShape { ELLIPSE = 0, ROUNDED_RECTANGLE = 1 };

// item order is important!!!!
enum class BoundaryType {
    btBottomRight,
    btBottom,
    btBottomLeft,
    btRight,
    btLeft,
    btTopLeft,
    btTop,
    btTopRight,
    btNone
};
enum class CursorType {
    ctDefault,
    ctEdit,
    ctResizeVertical,
    ctResizeHorizontal,
    ctResizeDiagonalMain,
    ctResizeDiagonalAnti,
    ctCross,
    ctMove,
    ctColorPicker,
    ctBrush,
    ZOOM_IN,
    ZOOM_OUT
};
enum Axis { axisX, axisY };
}

#endif
