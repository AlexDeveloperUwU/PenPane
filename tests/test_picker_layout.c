/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>

#include "../src/picker_layout.h"

static const PickerMetrics LARGE = {1664, 1190, 200, 96, 36, 8, 12, 32};
static const PickerMetrics SMALL = {560, 400, 200, 96, 36, 8, 12, 32};

/** @brief Builds a grid whose windows have mixed shapes, some of them extreme. */
static PickerGrid mixed_grid(const PickerMetrics *metrics, int count)
{
    static const int SHAPES[] = {178, 146, 178, 60, 133, 900, 100};
    int ratios[PICKER_TILE_MAX];
    for (int i = 0; i < count; i++) {
        ratios[i] = SHAPES[i % 7];
    }
    return picker_grid(metrics, ratios, count);
}

/** @brief Builds a grid of windows that all have the shape of a wide screen. */
static PickerGrid wide_grid(const PickerMetrics *metrics, int count)
{
    int ratios[PICKER_TILE_MAX];
    for (int i = 0; i < count; i++) {
        ratios[i] = 178;
    }
    return picker_grid(metrics, ratios, count);
}

/** @brief Every count fits the limits, tiles do not overlap, and a point in a tile finds that tile. */
static void test_grid(void)
{
    const PickerMetrics *metrics[] = {&LARGE, &SMALL};
    const int counts[] = {1, 2, 10, PICKER_TILE_MAX};
    for (int m = 0; m < 2; m++) {
        for (int c = 0; c < 4; c++) {
            PickerGrid grid = mixed_grid(metrics[m], counts[c]);
            assert(grid.width <= metrics[m]->maxWidth && grid.height <= metrics[m]->maxHeight);
            for (int i = 0; i < counts[c]; i++) {
                int scroll = picker_reveal(&grid, 0, i);
                RECT rect;
                assert(picker_tile(&grid, scroll, i, &rect));
                assert(rect.left >= 0 && rect.right <= grid.width && rect.bottom <= grid.height);
                assert(picker_hit(&grid, scroll, rect.left, rect.top) == i);
                assert(picker_hit(&grid, scroll, rect.right - 1, rect.bottom - 1) == i);
                assert(picker_hit(&grid, scroll, rect.right, rect.top) == -1);
                assert(picker_hit(&grid, scroll, rect.left, rect.bottom) == -1);
            }
        }
    }
    PickerGrid many = wide_grid(&LARGE, 24);
    assert(many.tileHeight < wide_grid(&LARGE, 1).tileHeight && many.visibleRows == many.rows);
}

/** @brief Several windows make even, centered rows instead of one long line. */
static void test_rows(void)
{
    PickerGrid six = wide_grid(&LARGE, 6);
    assert(six.rows == 2 && six.items[2].row == 0 && six.items[3].row == 1);
    assert(six.items[0].left == six.items[3].left);
    PickerGrid seven = wide_grid(&LARGE, 7);
    assert(seven.rows == 2 && seven.items[3].row == 0 && seven.items[4].row == 1);
    int left = seven.items[4].left;
    int right = seven.width - seven.items[6].left - seven.items[6].width;
    assert(left > seven.items[0].left && left - right <= 1 && right - left <= 1);
    PickerGrid shapes = mixed_grid(&LARGE, 2);
    assert(shapes.items[0].width > shapes.items[1].width);
}

/** @brief Clicks on the header, outside, or beside a short row choose nothing. */
static void test_misses(void)
{
    PickerGrid grid = wide_grid(&LARGE, 7);
    int below = grid.header + grid.gap + grid.tileHeight + grid.gap + 5;
    assert(picker_hit(&grid, 0, 20, 5) == -1);
    assert(picker_hit(&grid, 0, -1, 100) == -1);
    assert(picker_hit(&grid, 0, 100, -50) == -1);
    assert(picker_hit(&grid, 0, grid.width + 40, 100) == -1);
    assert(picker_hit(&grid, 0, grid.items[0].left, below) == -1);
    assert(picker_hit(&grid, 0, grid.items[4].left, below) == 4);
}

/** @brief Arrow keys stop at the edges and move between rows to the nearest tile. */
static void test_keyboard(void)
{
    PickerGrid grid = wide_grid(&LARGE, 7);
    assert(picker_move(&grid, 0, -1, 0) == 0);
    assert(picker_move(&grid, 6, 1, 0) == 6);
    assert(picker_move(&grid, 3, 1, 0) == 4);
    assert(picker_move(&grid, 1, 0, -1) == 1);
    assert(picker_move(&grid, 5, 0, 1) == 5);
    assert(picker_move(&grid, 0, 0, 1) == 4);
    assert(picker_move(&grid, 3, 0, 1) == 6);
    int up = picker_move(&grid, 5, 0, -1);
    assert(up == 1 || up == 2);
}

/** @brief Scrolling moves as little as possible and never past the rows that exist. */
static void test_scroll(void)
{
    PickerGrid grid = wide_grid(&SMALL, 12);
    int last = grid.rows - grid.visibleRows;
    assert(last > 0);
    assert(picker_reveal(&grid, 0, 0) == 0);
    assert(picker_reveal(&grid, 0, 11) == last);
    assert(picker_reveal(&grid, last, 0) == 0);
    assert(picker_clamp_scroll(&grid, 99) == last);
    assert(picker_clamp_scroll(&grid, -1) == 0);
    RECT rect;
    assert(!picker_tile(&grid, last, 0, &rect) && !picker_tile(&grid, 0, 11, &rect));
}

int main(void)
{
    test_grid();
    test_rows();
    test_misses();
    test_keyboard();
    test_scroll();
    puts("picker layout tests passed");
    return 0;
}
