/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file dock.h
 * @brief Chooses where the floating panels go around the attached window.
 */
#ifndef PENPANE_DOCK_H
#define PENPANE_DOCK_H

#include "geometry.h"
#include "prefs.h"

/** @brief What the placement depends on. All rectangles are in screen coordinates. */
typedef struct DockSpace {
    RECT frame;
    RECT work;
    int gap;
    bool vertical;
} DockSpace;

/**
 * @brief Places the panels outside a window, each on its preferred side when there is room.
 *
 * The toolbar goes above the window (right of it with vertical menus), the properties to its left and the
 * history to its bottom left. A panel without room there tries the other sides, and goes inside the window
 * against an edge when no side has room. Panels avoid each other as long as any of those places is free.
 * @param space Window frame, work area of its monitor and distance to keep.
 * @param sizes Size of each panel, indexed by PanelId.
 * @param places Receives the top-left corner of each panel, always inside the work area when it fits there.
 */
void dock_place(const DockSpace *space, const SIZE sizes[PANEL_COUNT], POINT places[PANEL_COUNT]);

#endif
