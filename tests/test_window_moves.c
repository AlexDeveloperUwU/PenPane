/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>

#include "../src/window_moves.h"

#define WINDOWS 10

/**
 * @brief Creates a hidden tool window.
 * @return Window handle.
 */
static HWND create_window(void)
{
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, L"Static", L"", WS_POPUP, 0, 0, 50, 40, NULL, NULL,
                                  GetModuleHandleW(NULL), NULL);
    assert(window);
    return window;
}

/**
 * @brief Every window lands at its place, more than fit in one batch too; an empty place keeps the size.
 */
static void test_windows_land_at_their_place(void)
{
    HWND windows[WINDOWS];
    WindowMoves moves = {0};
    for (int i = 0; i < WINDOWS; i++) {
        windows[i] = create_window();
        int size = i % 2 == 0 ? 0 : 60 + i;
        window_moves_add(&moves, windows[i], (RECT){i * 10, i * 5, i * 10 + size, i * 5 + size});
    }
    assert(window_moves_apply(&moves));
    for (int i = 0; i < WINDOWS; i++) {
        RECT now;
        assert(GetWindowRect(windows[i], &now));
        assert(now.left == i * 10 && now.top == i * 5);
        assert(now.right - now.left == (i % 2 == 0 ? 50 : 60 + i));
        assert(now.bottom - now.top == (i % 2 == 0 ? 40 : 60 + i));
        DestroyWindow(windows[i]);
    }
}

/**
 * @brief A window that is gone is reported and does not keep the others from moving.
 */
static void test_missing_window_is_reported(void)
{
    HWND gone = create_window();
    HWND alive = create_window();
    DestroyWindow(gone);
    WindowMoves moves = {0};
    window_moves_add(&moves, gone, (RECT){10, 10, 10, 10});
    window_moves_add(&moves, alive, (RECT){30, 20, 30, 20});
    assert(!window_moves_apply(&moves));
    RECT now;
    assert(GetWindowRect(alive, &now) && now.left == 30 && now.top == 20);
    DestroyWindow(alive);
}

int main(void)
{
    test_windows_land_at_their_place();
    test_missing_window_is_reported();
    printf("window move tests passed\n");
    return 0;
}
