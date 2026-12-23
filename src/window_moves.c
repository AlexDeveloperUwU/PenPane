/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "window_moves.h"

/**
 * @brief Gives the flags of a move; layered windows never need a redraw after one.
 * @param place Target rectangle, empty to keep the size.
 * @return Flags for SetWindowPos.
 */
static UINT move_flags(RECT place)
{
    return SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | (IsRectEmpty(&place) ? SWP_NOSIZE : 0);
}

void window_moves_add(WindowMoves *moves, HWND window, RECT place)
{
    if (moves->count == WINDOW_MOVES_MAX) {
        window_moves_apply(moves);
        moves->count = 0;
    }
    moves->items[moves->count].window = window;
    moves->items[moves->count].place = place;
    moves->count++;
}

bool window_moves_apply(const WindowMoves *moves)
{
    HDWP batch = moves->count > 1 ? BeginDeferWindowPos(moves->count) : NULL;
    for (int i = 0; i < moves->count && batch; i++) {
        RECT place = moves->items[i].place;
        batch = DeferWindowPos(batch, moves->items[i].window, NULL, place.left, place.top,
                               place.right - place.left, place.bottom - place.top, move_flags(place));
    }
    if (batch && EndDeferWindowPos(batch)) {
        return true;
    }
    bool moved = true;
    for (int i = 0; i < moves->count; i++) {
        RECT place = moves->items[i].place;
        moved = SetWindowPos(moves->items[i].window, NULL, place.left, place.top, place.right - place.left,
                             place.bottom - place.top, move_flags(place)) &&
                moved;
    }
    return moved;
}
