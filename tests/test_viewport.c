/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>

#include "../src/viewport.h"

/** @brief Dragging the pointer right and down moves the view the other way, and the area follows it. */
static void test_drag_and_area(void)
{
    Viewport view = {0, 0};
    viewport_drag(&view, 30, -10);
    assert(view.x == -30 && view.y == 10);
    RECT area = viewport_area(&view, 1920, 1080);
    assert(area.left == -30 && area.top == 10 && area.right == 1890 && area.bottom == 1090);
}

/** @brief Exports cover all content plus a margin, fall back to the screen, and refuse oversized boards. */
static void test_export_region(void)
{
    RECT shown = {0, 0, 1920, 1080};
    RECT region;
    assert(viewport_export_region(NULL, shown, &region) && EqualRect(&region, &shown));
    RECT content = {-5000, 300, 7000, 900};
    assert(viewport_export_region(&content, shown, &region));
    assert(region.left == -5000 - VIEWPORT_EXPORT_MARGIN && region.right == 7000 + VIEWPORT_EXPORT_MARGIN);
    assert(region.top == 300 - VIEWPORT_EXPORT_MARGIN && region.bottom == 900 + VIEWPORT_EXPORT_MARGIN);
    RECT wide = {0, 0, VIEWPORT_EXPORT_MAX_SIDE, 10};
    RECT untouched = {1, 2, 3, 4};
    region = untouched;
    assert(!viewport_export_region(&wide, shown, &region) && EqualRect(&region, &untouched));
    RECT huge = {0, 0, 10000, 10000};
    assert(!viewport_export_region(&huge, shown, &region));
}

int main(void)
{
    test_drag_and_area();
    test_export_region();
    puts("viewport tests passed");
    return 0;
}
