/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "picker_layout.h"

#include <stdlib.h>

#define PICTURE_STEP 8
#define ROW_STEP 8
#define RATIO_MIN 80
#define RATIO_MAX 220

/**
 * @brief Limits a value to a range.
 * @param value Value to limit.
 * @param low Smallest result; wins when the range is empty.
 * @param high Largest result.
 * @return Limited value.
 */
static int clamp(int value, int low, int high)
{
    if (value > high) {
        value = high;
    }
    return value < low ? low : value;
}

/**
 * @brief Fills rows in order, starting a new one when the next tile does not fit.
 * @param grid Grid with the tile widths; receives the row and the place in its row of every tile.
 * @param limit Longest row.
 * @return Number of rows.
 */
static int wrap(PickerGrid *grid, int limit)
{
    int row = 0;
    int x = 0;
    for (int i = 0; i < grid->count; i++) {
        PickerItem *item = &grid->items[i];
        if (x > 0 && x + item->width > limit) {
            row++;
            x = 0;
        }
        item->row = row;
        item->left = x;
        x += item->width + grid->gap;
    }
    return row + 1;
}

/**
 * @brief Shortens the longest row as far as possible without adding rows, so that rows have similar lengths.
 * @param grid Wrapped grid.
 * @param limit Longest row allowed.
 */
static void balance(PickerGrid *grid, int limit)
{
    int widest = 0;
    for (int i = 0; i < grid->count; i++) {
        widest = max(widest, grid->items[i].width);
    }
    while (limit - ROW_STEP >= widest && wrap(grid, limit - ROW_STEP) == grid->rows) {
        limit -= ROW_STEP;
    }
    wrap(grid, limit);
}

/**
 * @brief Sets the picker width from the longest row and centers the others.
 * @param grid Wrapped grid.
 */
static void center_rows(PickerGrid *grid)
{
    int lengths[PICKER_TILE_MAX] = {0};
    int longest = 0;
    for (int i = 0; i < grid->count; i++) {
        const PickerItem *item = &grid->items[i];
        lengths[item->row] = item->left + item->width;
        longest = max(longest, lengths[item->row]);
    }
    for (int i = 0; i < grid->count; i++) {
        PickerItem *item = &grid->items[i];
        item->left += grid->gap + (longest - lengths[item->row]) / 2;
    }
    grid->width = longest + 2 * grid->gap;
}

PickerGrid picker_grid(const PickerMetrics *metrics, const int *ratios, int count)
{
    PickerGrid grid = {.count = count, .gap = metrics->gap, .header = metrics->header};
    int roomX = metrics->maxWidth - 2 * metrics->gap;
    int roomY = metrics->maxHeight - metrics->header - metrics->gap;
    for (int height = metrics->pictureHeight;; height -= PICTURE_STEP) {
        int picture = max(height, metrics->minPictureHeight);
        for (int i = 0; i < count; i++) {
            int width = picture * clamp(ratios[i], RATIO_MIN, RATIO_MAX) / 100 + 2 * metrics->padding;
            grid.items[i].width = min(width, roomX);
        }
        grid.tileHeight = picture + metrics->caption + metrics->padding;
        grid.rows = wrap(&grid, roomX);
        grid.visibleRows = clamp(roomY / (grid.tileHeight + grid.gap), 1, grid.rows);
        if (grid.visibleRows == grid.rows || picture == metrics->minPictureHeight) {
            break;
        }
    }
    balance(&grid, roomX);
    center_rows(&grid);
    grid.height = grid.header + grid.gap + grid.visibleRows * (grid.tileHeight + grid.gap);
    return grid;
}

bool picker_tile(const PickerGrid *grid, int scroll, int index, RECT *rect)
{
    if (index < 0 || index >= grid->count) {
        return false;
    }
    const PickerItem *item = &grid->items[index];
    int row = item->row - scroll;
    if (row < 0 || row >= grid->visibleRows) {
        return false;
    }
    int y = grid->header + grid->gap + row * (grid->tileHeight + grid->gap);
    *rect = (RECT){item->left, y, item->left + item->width, y + grid->tileHeight};
    return true;
}

int picker_hit(const PickerGrid *grid, int scroll, int x, int y)
{
    for (int i = 0; i < grid->count; i++) {
        RECT rect;
        if (picker_tile(grid, scroll, i, &rect) && x >= rect.left && x < rect.right && y >= rect.top &&
            y < rect.bottom) {
            return i;
        }
    }
    return -1;
}

int picker_move(const PickerGrid *grid, int index, int dx, int dy)
{
    if (dy == 0) {
        return clamp(index + dx, 0, grid->count - 1);
    }
    const PickerItem *from = &grid->items[index];
    int best = index;
    int nearest = 0;
    for (int i = 0; i < grid->count; i++) {
        const PickerItem *item = &grid->items[i];
        int distance = abs(2 * item->left + item->width - 2 * from->left - from->width);
        if (item->row == from->row + dy && (best == index || distance < nearest)) {
            best = i;
            nearest = distance;
        }
    }
    return best;
}

int picker_clamp_scroll(const PickerGrid *grid, int scroll)
{
    return clamp(scroll, 0, grid->rows - grid->visibleRows);
}

int picker_reveal(const PickerGrid *grid, int scroll, int index)
{
    int row = grid->items[index].row;
    if (row < scroll) {
        scroll = row;
    } else if (row >= scroll + grid->visibleRows) {
        scroll = row - grid->visibleRows + 1;
    }
    return picker_clamp_scroll(grid, scroll);
}
