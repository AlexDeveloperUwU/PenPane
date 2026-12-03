/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "viewport.h"

void viewport_drag(Viewport *view, int dx, int dy)
{
    view->x -= dx;
    view->y -= dy;
}

RECT viewport_area(const Viewport *view, int width, int height)
{
    RECT area = {view->x, view->y, view->x + width, view->y + height};
    return area;
}

bool viewport_export_region(const RECT *content, RECT shown, RECT *region)
{
    RECT chosen = content ? rect_inflate(*content, VIEWPORT_EXPORT_MARGIN) : shown;
    long long width = (long long)chosen.right - chosen.left;
    long long height = (long long)chosen.bottom - chosen.top;
    if (width > VIEWPORT_EXPORT_MAX_SIDE || height > VIEWPORT_EXPORT_MAX_SIDE ||
        width * height > VIEWPORT_EXPORT_MAX_PIXELS) {
        return false;
    }
    *region = chosen;
    return true;
}
