/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "dock.h"

#define SPOT_COUNT 4

/** @brief Edge of the window a panel sits at. */
typedef enum Side { SIDE_TOP, SIDE_BOTTOM, SIDE_LEFT, SIDE_RIGHT } Side;

/** @brief Position along that edge. */
typedef enum Align { ALIGN_START, ALIGN_CENTER, ALIGN_END } Align;

/** @brief A place relative to the window. */
typedef struct Spot {
    Side side;
    Align align;
} Spot;

/**
 * @brief Gives the places a panel tries, best first.
 * @param panel Panel to place.
 * @param vertical true with vertical menus.
 * @return SPOT_COUNT places.
 */
static const Spot *spots_for(PanelId panel, bool vertical)
{
    static const Spot TOOLBAR[SPOT_COUNT] = {{SIDE_TOP, ALIGN_CENTER},
                                             {SIDE_BOTTOM, ALIGN_CENTER},
                                             {SIDE_LEFT, ALIGN_START},
                                             {SIDE_RIGHT, ALIGN_START}};
    static const Spot TOOLBAR_VERTICAL[SPOT_COUNT] = {{SIDE_RIGHT, ALIGN_CENTER},
                                                      {SIDE_LEFT, ALIGN_CENTER},
                                                      {SIDE_TOP, ALIGN_CENTER},
                                                      {SIDE_BOTTOM, ALIGN_CENTER}};
    static const Spot PROPERTIES[SPOT_COUNT] = {{SIDE_LEFT, ALIGN_START},
                                                {SIDE_RIGHT, ALIGN_START},
                                                {SIDE_TOP, ALIGN_START},
                                                {SIDE_BOTTOM, ALIGN_START}};
    static const Spot HISTORY[SPOT_COUNT] = {
        {SIDE_LEFT, ALIGN_END}, {SIDE_BOTTOM, ALIGN_START}, {SIDE_RIGHT, ALIGN_END}, {SIDE_TOP, ALIGN_START}};
    if (panel == PANEL_TOOLBAR) {
        return vertical ? TOOLBAR_VERTICAL : TOOLBAR;
    }
    return panel == PANEL_PROPERTIES ? PROPERTIES : HISTORY;
}

/**
 * @brief Aligns a length inside a range.
 * @param start Start of the range.
 * @param end End of the range.
 * @param length Length to align.
 * @param align Position in the range.
 * @return Start of the aligned length.
 */
static int aligned(int start, int end, int length, Align align)
{
    if (align == ALIGN_START) {
        return start;
    }
    return align == ALIGN_END ? end - length : start + (end - start - length) / 2;
}

/**
 * @brief Moves a start position so that a length stays inside a range; a longer length starts at the range.
 * @param position Wanted start.
 * @param length Length to keep inside.
 * @param start Start of the range.
 * @param end End of the range.
 * @return Adjusted start.
 */
static int slide(int position, int length, int start, int end)
{
    if (position + length > end) {
        position = end - length;
    }
    return position < start ? start : position;
}

/**
 * @brief Rectangle of a panel at one side of an area, slid along that side to stay in the work area.
 * @param area Area the panel sits at.
 * @param work Work area of the monitor.
 * @param size Panel size.
 * @param spot Side and position along it.
 * @param offset Distance to the area for a panel outside it, or 0 for one inside, touching the edge.
 * @return Panel rectangle; it can leave the work area only across the side.
 */
static RECT panel_at(const RECT *area, const RECT *work, SIZE size, Spot spot, int offset)
{
    int x;
    int y;
    bool outward = offset > 0;
    if (spot.side == SIDE_TOP || spot.side == SIDE_BOTTOM) {
        x = slide(aligned(area->left, area->right, size.cx, spot.align), size.cx, work->left, work->right);
        y = spot.side == SIDE_TOP ? area->top - offset - (outward ? size.cy : 0)
                                  : area->bottom + offset - (outward ? 0 : size.cy);
    } else {
        y = slide(aligned(area->top, area->bottom, size.cy, spot.align), size.cy, work->top, work->bottom);
        x = spot.side == SIDE_LEFT ? area->left - offset - (outward ? size.cx : 0)
                                   : area->right + offset - (outward ? 0 : size.cx);
    }
    return (RECT){x, y, x + size.cx, y + size.cy};
}

/**
 * @brief Tells whether a rectangle is inside the work area and clear of the panels placed before it.
 * @param rect Rectangle to test.
 * @param work Work area.
 * @param placed Panels placed so far.
 * @param count Number of placed panels.
 * @return true when the place is free.
 */
static bool is_free(const RECT *rect, const RECT *work, const RECT *placed, int count)
{
    if (rect->left < work->left || rect->top < work->top || rect->right > work->right ||
        rect->bottom > work->bottom) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        RECT shared;
        if (IntersectRect(&shared, rect, &placed[i])) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Moves a panel away from the window until it is past a panel it overlaps.
 * @param rect Panel rectangle to move.
 * @param side Side of the window the panel is at.
 * @param other Panel that was placed before.
 * @param gap Distance to keep.
 */
static void push_past(RECT *rect, Side side, const RECT *other, int gap)
{
    RECT shared;
    if (!IntersectRect(&shared, rect, other)) {
        return;
    }
    int dx = 0;
    int dy = 0;
    if (side == SIDE_TOP) {
        dy = other->top - gap - rect->bottom;
    } else if (side == SIDE_BOTTOM) {
        dy = other->bottom + gap - rect->top;
    } else if (side == SIDE_LEFT) {
        dx = other->left - gap - rect->right;
    } else {
        dx = other->right + gap - rect->left;
    }
    OffsetRect(rect, dx, dy);
}

/**
 * @brief Finds the best free place for one panel.
 * @param space Placement input.
 * @param size Panel size.
 * @param spots Places to try, best first.
 * @param placed Panels placed so far.
 * @param count Number of placed panels.
 * @return Panel rectangle.
 */
static RECT find_place(const DockSpace *space, SIZE size, const Spot *spots, const RECT *placed, int count)
{
    for (int i = 0; i < SPOT_COUNT; i++) {
        RECT rect = panel_at(&space->frame, &space->work, size, spots[i], space->gap);
        if (is_free(&rect, &space->work, placed, count)) {
            return rect;
        }
    }
    for (int i = 0; i < SPOT_COUNT; i++) {
        RECT rect = panel_at(&space->frame, &space->work, size, spots[i], space->gap);
        for (int j = 0; j < count; j++) {
            push_past(&rect, spots[i].side, &placed[j], space->gap);
        }
        if (is_free(&rect, &space->work, placed, count)) {
            return rect;
        }
    }
    RECT inside;
    if (!IntersectRect(&inside, &space->frame, &space->work)) {
        inside = space->work;
    }
    InflateRect(&inside, -space->gap, -space->gap);
    for (int i = 0; i < SPOT_COUNT; i++) {
        RECT rect = panel_at(&inside, &space->work, size, spots[i], 0);
        if (is_free(&rect, &space->work, placed, count)) {
            return rect;
        }
    }
    RECT rect = panel_at(&inside, &space->work, size, spots[0], 0);
    int x = slide(rect.left, size.cx, space->work.left, space->work.right);
    int y = slide(rect.top, size.cy, space->work.top, space->work.bottom);
    return (RECT){x, y, x + size.cx, y + size.cy};
}

void dock_place(const DockSpace *space, const SIZE sizes[PANEL_COUNT], POINT places[PANEL_COUNT])
{
    RECT placed[PANEL_COUNT];
    for (int i = 0; i < PANEL_COUNT; i++) {
        placed[i] = find_place(space, sizes[i], spots_for((PanelId)i, space->vertical), placed, i);
        places[i] = (POINT){placed[i].left, placed[i].top};
    }
}
