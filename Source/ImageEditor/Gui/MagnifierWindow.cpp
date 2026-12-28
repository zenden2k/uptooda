#include "MagnifierWindow.h"

#include <algorithm>
#include <cfloat>
#include <cstring>

#include "Gui/Helpers/DPIHelper.h"

namespace ImageEditor {
namespace {
constexpr float RIM_WIDTH = 6.0f;
constexpr float FRAME_SCALE = 16.0f;

int CellSize(HWND editor) {
    return MulDiv(14, DPIHelper::GetDpiForWindow(editor), USER_DEFAULT_SCREEN_DPI);
}

CPoint Constrain(CPoint point, const CRect& bounds, int size) {
    return { std::clamp(point.x, bounds.left, std::max(bounds.left, bounds.right - size)),
             std::clamp(point.y, bounds.top, std::max(bounds.top, bounds.bottom - size)) };
}

// The closest free position is either the requested one or flush with an obstacle on one or both axes.
CPoint FindPosition(CPoint preferred, const CRect& bounds, int size, std::array<CRect, 4> obstacles, int gap) {
    const CPoint start = Constrain(preferred, bounds, size);
    std::vector<LONG> xs { start.x }, ys { start.y };
    for (auto& rect : obstacles) {
        if (rect.IsRectEmpty())
            continue;
        rect.InflateRect(gap, gap);
        xs.insert(xs.end(), { rect.left - size, rect.right });
        ys.insert(ys.end(), { rect.top - size, rect.bottom });
    }

    CPoint best = start;
    LONG bestOverlap = LONG_MAX;
    double bestDistance = DBL_MAX;
    for (LONG x : xs) {
        for (LONG y : ys) {
            const CPoint point = Constrain({ x, y }, bounds, size);
            const CRect candidate(point, CSize(size, size));
            LONG overlap = 0;
            for (const auto& rect : obstacles) {
                CRect intersection;
                if (intersection.IntersectRect(candidate, rect))
                    overlap += intersection.Width() * intersection.Height();
            }
            if (!overlap && point == start)
                return start;
            const double dx = point.x - preferred.x;
            const double dy = point.y - preferred.y;
            const double distance = dx * dx + dy * dy;
            if (overlap < bestOverlap || (overlap == bestOverlap && distance < bestDistance)) {
                best = point;
                bestOverlap = overlap;
                bestDistance = distance;
            }
        }
    }
    return best;
}
}

void MagnifierWindow::create(HWND editor, bool followCursor) {
    followCursor_ = followCursor;
    cell_ = CellSize(editor);
    Create(editor, CRect(0, 0, diameter(), diameter()), nullptr, WS_POPUP,
           WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | (followCursor ? WS_EX_TRANSPARENT : 0));
}

int MagnifierWindow::diameter() const {
    return (COUNT + 2) * cell_;
}

void MagnifierWindow::place(const CRect& view, const CRect& horizontal, const CRect& vertical, const CRect& options,
                            bool windowed) {
    if (!IsWindow() || view.IsRectEmpty() || ::IsIconic(GetParent()))
        return;
    view_ = view;
    obstacles_ = { horizontal, vertical, options };
    windowed_ = windowed;
    cursorMonitor_ = nullptr;
    const int cell = CellSize(GetParent());
    if (cell != cell_) {
        cell_ = cell;
        frame_.clear();
        render();
    }

    if (followCursor_) {
        POINT cursor;
        if (::GetCursorPos(&cursor))
            trackCursor(cursor, false);
        return;
    }
    const int size = diameter();
    const int gap = cell_ / 2;
    CPoint target(view.right - size - gap, view.bottom - size - gap);
    if (offset_) {
        target = view.TopLeft() + *offset_;
    } else if (!windowed && horizontal.IsRectEmpty() && vertical.IsRectEmpty()) {
        POINT cursor;
        if (::GetCursorPos(&cursor)) {
            cursorMonitor_ = ::MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
            if (placeOnMonitor(cursorMonitor_))
                return;
        }
    } else if (!windowed) {
        const bool left = vertical.CenterPoint().x < horizontal.CenterPoint().x;
        const bool top = horizontal.CenterPoint().y < vertical.CenterPoint().y;
        target.x = left ? horizontal.left - gap - size : horizontal.right + gap;
        target.y = top ? vertical.top - gap - size : vertical.bottom + gap;
    }

    preferred_ = target;
    moveTo(target);
}

void MagnifierWindow::trackCursor(POINT cursor, bool drawing) {
    if (!IsWindow() || view_.IsRectEmpty())
        return;
    if (followCursor_) {
        moveTo(Constrain(cursor, view_, 1));
        return;
    }
    if (cursorMonitor_ && !offset_) {
        const HMONITOR monitor = ::MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
        if (monitor != cursorMonitor_ && placeOnMonitor(monitor))
            cursorMonitor_ = monitor;
    }
    if (drawing)
        avoidCursor(cursor);
}

bool MagnifierWindow::placeOnMonitor(HMONITOR monitor) {
    MONITORINFO info { sizeof(info) };
    if (!::GetMonitorInfo(monitor, &info))
        return false;
    const int inset = diameter() + cell_ / 2;
    preferred_ = CPoint(info.rcMonitor.right - inset, info.rcMonitor.bottom - inset);
    moveTo(preferred_);
    return true;
}

void MagnifierWindow::avoidCursor(CPoint cursor) {
    if (!IsWindow() || !IsWindowVisible())
        return;

    CRect rect;
    GetWindowRect(rect);
    // Hit-test the outer rim, excluding the shadow and transparent corners.
    const CSize delta = cursor - rect.CenterPoint();
    const float radius = cell_ * (COUNT / 2.0f + RIM_WIDTH / FRAME_SCALE);
    if (delta.cx * delta.cx + delta.cy * delta.cy > radius * radius)
        return;

    // Leave room for the rest of the stroke instead of nudging the lens on every mouse move.
    cursorArea_ = CRect(cursor, CSize(0, 0));
    cursorArea_.InflateRect(diameter() / 2, diameter() / 2);
    moveTo(preferred_);
}

void MagnifierWindow::finishDrawing() {
    if (!cursorArea_.IsRectEmpty()) {
        cursorArea_.SetRectEmpty();
        moveTo(preferred_);
    }
}

void MagnifierWindow::moveTo(CPoint target, bool dragging) {
    const int size = diameter();
    MONITORINFO info { sizeof(info) };
    CRect bounds = view_;
    const CRect desired(target, CSize(size, size));
    const HMONITOR monitor = followCursor_ ? ::MonitorFromPoint(target, MONITOR_DEFAULTTONEAREST)
                                           : ::MonitorFromRect(desired, MONITOR_DEFAULTTONEAREST);
    if (::GetMonitorInfo(monitor, &info)) {
        const CRect screen = windowed_ ? info.rcWork : info.rcMonitor;
        CRect visible;
        if (visible.IntersectRect(view_, screen) && visible.Width() >= size && visible.Height() >= size)
            bounds = visible;
        else
            bounds = screen;
    }

    CRect avoid = cursorArea_;
    if (followCursor_) {
        const int gap = 2 * cell_;
        avoid = CRect(target, CSize(1, 1));
        avoid.InflateRect(cell_, cell_);
        target.x += target.x + gap + size <= bounds.right ? gap : -gap - size;
        target.y += target.y + gap + size <= bounds.bottom ? gap : -gap - size;
    }
    const CPoint point = dragging
        ? Constrain(target, bounds, size)
        : FindPosition(target, bounds, size, { obstacles_[0], obstacles_[1], obstacles_[2], avoid }, cell_ / 2);
    SetWindowPos(nullptr, point.x, point.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

LRESULT MagnifierWindow::onSetCursor(UINT, WPARAM, LPARAM, BOOL&) {
    ::SetCursor(::LoadCursor(nullptr, IDC_SIZEALL));
    return TRUE;
}

LRESULT MagnifierWindow::onMouse(UINT message, WPARAM, LPARAM lParam, BOOL&) {
    CPoint point(lParam);
    if (message == WM_LBUTTONDOWN) {
        grip_ = point;
        SetCapture();
    } else if (GetCapture() == m_hWnd) {
        if (message == WM_LBUTTONUP) {
            ReleaseCapture();
            if (offset_) {
                preferred_ = view_.TopLeft() + *offset_;
                moveTo(preferred_);
            }
        } else {
            ClientToScreen(&point);
            const CPoint target = point - CSize(grip_);
            offset_ = target - CSize(view_.TopLeft());
            moveTo(target, true);
        }
    }
    return 0;
}

void MagnifierWindow::sample(Gdiplus::Bitmap& image, POINT center) {
    using namespace Gdiplus;
    const Rect grid(center.x - COUNT / 2, center.y - COUNT / 2, COUNT, COUNT);
    Rect source = grid;
    if (!source.Intersect(Rect(0, 0, image.GetWidth(), image.GetHeight())))
        return;
    BitmapData data;
    if (image.LockBits(&source, ImageLockModeRead, PixelFormat32bppARGB, &data) != Ok)
        return;

    Pixels pixels;
    pixels.fill(0xff51565e);
    for (int y = 0; y < source.Height; ++y) {
        const auto* row = static_cast<const BYTE*>(data.Scan0) + y * data.Stride;
        const int offset = (source.Y - grid.Y + y) * COUNT + source.X - grid.X;
        std::memcpy(pixels.data() + offset, row, source.Width * sizeof(DWORD));
    }
    image.UnlockBits(&data);
    if (pixels_ != pixels) {
        pixels_ = pixels;
        render();
    }
}

void MagnifierWindow::prepareFrame() {
    using namespace Gdiplus;
    const int size = diameter();
    frame_.resize(size * size);
    Bitmap layer(size, size, size * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(frame_.data()));
    Graphics graphics(&layer);
    graphics.Clear(Color::Transparent);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias8x8);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    const REAL scale = cell_ / FRAME_SCALE;
    const auto disc = [&](Brush& brush, REAL inset, REAL offset = 0) {
        const REAL edge = cell_ + inset * scale;
        graphics.FillEllipse(&brush, edge, edge + offset * scale, size - 2 * edge, size - 2 * edge);
    };

    // Fade the shadow outwards, leaving the pixels inside the lens fully opaque.
    for (int i = 0; i < 8; ++i) {
        SolidBrush shadow(Color(4 + 3 * i, 8, 15, 25));
        disc(shadow, -13.0f + i, 2.0f);
    }
    SolidBrush rim(Color(27, 35, 46));
    LinearGradientBrush bevel(Point(0, 0), Point(0, size), Color(255, 255, 255), Color(151, 166, 185));
    disc(rim, -RIM_WIDTH);
    disc(bevel, -5);
    disc(rim, -1.5f);
}

void MagnifierWindow::render() {
    using namespace Gdiplus;
    if (!pixels_)
        return;

    const int size = diameter();
    const int width = COUNT * cell_;
    Bitmap grid(width, width, PixelFormat32bppPARGB);
    {
        Graphics graphics(&grid);
        SolidBrush pixel(Color::Black);
        SolidBrush highlight(Color(85, 255, 190, 25));
        for (int y = 0; y < COUNT; ++y) {
            for (int x = 0; x < COUNT; ++x) {
                const Rect cell(x * cell_, y * cell_, cell_, cell_);
                pixel.SetColor(Color((*pixels_)[y * COUNT + x]));
                graphics.FillRectangle(&pixel, cell);
                if ((x == COUNT / 2) != (y == COUNT / 2))
                    graphics.FillRectangle(&highlight, cell);
            }
        }

        // Two tones keep the grid legible on both light and dark pixels.
        SolidBrush dark(Color(140, 0, 0, 0)), light(Color(100, 255, 255, 255));
        for (int i = 1; i < COUNT; ++i) {
            const int pos = i * cell_;
            graphics.FillRectangle(&dark, pos - 1, 0, 1, width);
            graphics.FillRectangle(&dark, 0, pos - 1, width, 1);
            graphics.FillRectangle(&light, pos, 0, 1, width);
            graphics.FillRectangle(&light, 0, pos, width, 1);
        }
        const int mid = COUNT / 2 * cell_;
        Pen outline(Color::Black, 3.0f), accent(Color(255, 203, 40), 1.0f);
        graphics.DrawRectangle(&outline, mid, mid, cell_, cell_);
        graphics.DrawRectangle(&accent, mid, mid, cell_, cell_);
    }

    BITMAPINFO info { };
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    CBitmap bitmap;
    if (!bitmap.CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0))
        return;
    if (frame_.empty())
        prepareFrame();
    std::memcpy(bits, frame_.data(), frame_.size() * sizeof(DWORD));
    {
        Bitmap layer(size, size, size * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
        Graphics graphics(&layer);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias8x8);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        TextureBrush texture(&grid);
        texture.TranslateTransform(static_cast<REAL>(cell_), static_cast<REAL>(cell_));
        graphics.FillEllipse(&texture, cell_, cell_, width, width);
    }

    CDC dc;
    dc.CreateCompatibleDC(nullptr);
    const auto previous = dc.SelectBitmap(bitmap);
    POINT origin { };
    SIZE extent { size, size };
    BLENDFUNCTION blend { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    if (::UpdateLayeredWindow(m_hWnd, nullptr, nullptr, &extent, dc, &origin, 0, &blend, ULW_ALPHA)
        && !IsWindowVisible())
        ShowWindow(SW_SHOWNOACTIVATE);
    dc.SelectBitmap(previous);
}
}
