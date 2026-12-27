#pragma once

#include <climits>
#include <cstdlib>
#include <windows.h>

namespace ImageEditor {

// Keep the original position when possible. A docked panel cannot move independently of its toolbar.
inline bool PlaceOptionsPanel(RECT& panel, const RECT& object, const RECT& bounds, bool floating) {
    RECT overlap;
    if (!IntersectRect(&overlap, &panel, &object))
        return true;
    if (!floating)
        return false;

    const LONG width = panel.right - panel.left;
    const LONG height = panel.bottom - panel.top;
    LONG bestDistance = LONG_MAX;
    RECT best { };
    auto consider = [&](LONG x, LONG y) {
        if (x < bounds.left || y < bounds.top || x + width > bounds.right || y + height > bounds.bottom)
            return;
        const LONG distance = std::abs(x - panel.left) + std::abs(y - panel.top);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = { x, y, x + width, y + height };
        }
    };
    consider(object.right, panel.top);
    consider(object.left - width, panel.top);
    consider(panel.left, object.bottom);
    consider(panel.left, object.top - height);
    if (bestDistance == LONG_MAX)
        return false;
    panel = best;
    return true;
}
}
