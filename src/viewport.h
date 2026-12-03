/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file viewport.h
 * @brief Pan offset of the infinite whiteboard and the area an export of it covers.
 */
#ifndef PENPANE_VIEWPORT_H
#define PENPANE_VIEWPORT_H

#include "geometry.h"

/** @brief Blank border, in pixels, around the content of a whiteboard export. */
#define VIEWPORT_EXPORT_MARGIN 24

/** @brief Longest edge of a whiteboard export. */
#define VIEWPORT_EXPORT_MAX_SIDE 16384

/** @brief Most pixels of a whiteboard export, which is 256 MB of 32-bit pixels. */
#define VIEWPORT_EXPORT_MAX_PIXELS (64LL * 1024 * 1024)

/** @brief Whiteboard position: the board coordinate shown at the top-left corner of the screen. */
typedef struct Viewport {
    int x;
    int y;
} Viewport;

/**
 * @brief Moves the view so that the board follows a pointer drag.
 * @param view View to move.
 * @param dx Pointer movement in pixels to the right.
 * @param dy Pointer movement in pixels downwards.
 */
void viewport_drag(Viewport *view, int dx, int dy);

/**
 * @brief Rectangle of board coordinates a screen of the given size shows.
 * @param view Current view.
 * @param width Screen width in pixels.
 * @param height Screen height in pixels.
 * @return Board rectangle starting at the view position.
 */
RECT viewport_area(const Viewport *view, int width, int height);

/**
 * @brief Chooses the board rectangle a whiteboard export covers.
 *
 * Everything on the board is included, with a margin. An empty board exports what the screen shows.
 * @param content Union of every element, or NULL when the board is empty.
 * @param shown Board rectangle currently on screen.
 * @param region Receives the export rectangle in board coordinates.
 * @return false when the rectangle is larger than the export limits allow; region is untouched then.
 */
bool viewport_export_region(const RECT *content, RECT shown, RECT *region);

#endif
