/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file window_moves.h
 * @brief Collects moves of several layered windows, so that they happen together and cost little.
 */
#ifndef PENPANE_WINDOW_MOVES_H
#define PENPANE_WINDOW_MOVES_H

#include <stdbool.h>
#include <windows.h>

#define WINDOW_MOVES_MAX 8

/** @brief Moves waiting for window_moves_apply; start with a zeroed one. */
typedef struct WindowMoves {
    struct {
        HWND window;
        RECT place;
    } items[WINDOW_MOVES_MAX];
    int count;
} WindowMoves;

/**
 * @brief Adds a move; the order of the windows on the screen does not change.
 * @param moves Moves to extend; when it is full, the earlier moves happen now.
 * @param window Window to move.
 * @param place New screen rectangle; an empty one keeps the size and moves the top-left corner.
 */
void window_moves_add(WindowMoves *moves, HWND window, RECT place);

/**
 * @brief Moves all windows at once, or one by one when the system refuses that.
 * @param moves Moves to carry out.
 * @return false when a window could not be moved.
 */
bool window_moves_apply(const WindowMoves *moves);

#endif
