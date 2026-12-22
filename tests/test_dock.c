/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>

#include "../src/dock.h"

#define GAP 8

static const RECT WORK = {0, 0, 2560, 1400};
static const SIZE SIZES[PANEL_COUNT] = {{640, 44}, {200, 420}, {300, 44}};
static const SIZE VERTICAL_SIZES[PANEL_COUNT] = {{44, 640}, {200, 420}, {44, 300}};

/** @brief Panel rectangles of the last placement. */
static RECT panels[PANEL_COUNT];

/**
 * @brief Places the panels and checks what must hold everywhere: inside the work area and apart.
 * @param frame Window frame.
 * @param work Work area.
 * @param vertical true with vertical menus.
 */
static void place(RECT frame, RECT work, bool vertical)
{
    const SIZE *sizes = vertical ? VERTICAL_SIZES : SIZES;
    DockSpace space = {frame, work, GAP, vertical};
    POINT places[PANEL_COUNT];
    dock_place(&space, sizes, places);
    for (int i = 0; i < PANEL_COUNT; i++) {
        panels[i] = (RECT){places[i].x, places[i].y, places[i].x + sizes[i].cx, places[i].y + sizes[i].cy};
        assert(panels[i].left >= work.left && panels[i].right <= work.right);
        assert(panels[i].top >= work.top && panels[i].bottom <= work.bottom);
        for (int j = 0; j < i; j++) {
            RECT shared;
            assert(!IntersectRect(&shared, &panels[i], &panels[j]));
        }
    }
}

/**
 * @brief Tells whether a panel covers part of a window.
 * @param panel Panel index.
 * @param frame Window frame.
 * @return true when they overlap.
 */
static bool covers(int panel, RECT frame)
{
    RECT shared;
    return IntersectRect(&shared, &panels[panel], &frame) != 0;
}

/** @brief With room on every side, each panel is on its preferred side and none covers the window. */
static void test_room_everywhere(void)
{
    RECT frame = {600, 300, 1800, 1000};
    place(frame, WORK, false);
    assert(panels[PANEL_TOOLBAR].bottom == frame.top - GAP);
    assert(panels[PANEL_TOOLBAR].left + panels[PANEL_TOOLBAR].right == frame.left + frame.right);
    assert(panels[PANEL_PROPERTIES].right == frame.left - GAP && panels[PANEL_PROPERTIES].top == frame.top);
    assert(panels[PANEL_HISTORY].right == frame.left - GAP && panels[PANEL_HISTORY].bottom == frame.bottom);
    place(frame, WORK, true);
    assert(panels[PANEL_TOOLBAR].left == frame.right + GAP);
    for (int i = 0; i < PANEL_COUNT; i++) {
        assert(!covers(i, frame));
    }
}

/** @brief Against an edge, the panels move to another side instead of covering the window. */
static void test_edges(void)
{
    const RECT frames[] = {
        {600, 0, 1800, 700}, {600, 700, 1800, 1400}, {0, 300, 1200, 1000}, {1360, 300, 2560, 1000}};
    for (int vertical = 0; vertical < 2; vertical++) {
        for (int f = 0; f < 4; f++) {
            place(frames[f], WORK, vertical != 0);
            for (int i = 0; i < PANEL_COUNT; i++) {
                assert(!covers(i, frames[f]));
            }
        }
    }
}

/** @brief A maximized window has no outside, so the panels go inside; its frame may exceed the screen. */
static void test_maximized(void)
{
    place(WORK, WORK, false);
    assert(panels[PANEL_TOOLBAR].top == GAP && panels[PANEL_PROPERTIES].left == GAP);
    assert(panels[PANEL_HISTORY].bottom == WORK.bottom - GAP);
    place((RECT){-8, -8, 2568, 1408}, WORK, true);
    assert(panels[PANEL_TOOLBAR].right == WORK.right - GAP);
}

/** @brief A monitor left of the main one has negative coordinates, and a window can be partly off screen. */
static void test_other_monitor(void)
{
    RECT work = {-1920, 0, 0, 1040};
    RECT frame = {-1500, 200, -500, 800};
    place(frame, work, false);
    assert(!covers(PANEL_TOOLBAR, frame) && panels[PANEL_TOOLBAR].bottom == frame.top - GAP);
    place((RECT){-2300, 500, -1500, 1300}, work, false);
    place((RECT){-300, -200, 500, 300}, work, true);
}

/** @brief Small windows keep the panels apart, and a screen too small for them does not break anything. */
static void test_small(void)
{
    place((RECT){1000, 600, 1160, 700}, WORK, false);
    place((RECT){1000, 600, 1160, 700}, WORK, true);
    DockSpace tiny = {{0, 0, 100, 100}, {0, 0, 100, 100}, GAP, false};
    POINT places[PANEL_COUNT];
    dock_place(&tiny, SIZES, places);
    assert(places[PANEL_TOOLBAR].x == 0 && places[PANEL_PROPERTIES].y == 0);
}

int main(void)
{
    test_room_everywhere();
    test_edges();
    test_maximized();
    test_other_monitor();
    test_small();
    puts("dock tests passed");
    return 0;
}
