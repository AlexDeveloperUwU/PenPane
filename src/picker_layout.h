/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file picker_layout.h
 * @brief Rows of the window picker: tile sizes, rows in view, keyboard movement and hit testing.
 *
 * Every picture has the same height and the width its window needs. Rows are centered and about equally long.
 */
#ifndef PENPANE_PICKER_LAYOUT_H
#define PENPANE_PICKER_LAYOUT_H

#include "geometry.h"

#define PICKER_TILE_MAX 65

/** @brief Limits and fixed sizes of the picker, in pixels. */
typedef struct PickerMetrics {
    int maxWidth;
    int maxHeight;
    int pictureHeight;
    int minPictureHeight;
    int caption;
    int padding;
    int gap;
    int header;
} PickerMetrics;

/** @brief Place of one tile. */
typedef struct PickerItem {
    int row;
    int left;
    int width;
} PickerItem;

/** @brief Computed rows; width and height are the size of the whole picker. */
typedef struct PickerGrid {
    int count;
    int rows;
    int visibleRows;
    int tileHeight;
    int gap;
    int header;
    int width;
    int height;
    PickerItem items[PICKER_TILE_MAX];
} PickerGrid;

/**
 * @brief Chooses the largest pictures that show everything, or the smallest ones and fewer rows in view.
 * @param metrics Limits and fixed sizes.
 * @param ratios Width of each picture as a percentage of its height; extreme values are limited.
 * @param count Number of tiles, from 1 to PICKER_TILE_MAX.
 * @return Grid.
 */
PickerGrid picker_grid(const PickerMetrics *metrics, const int *ratios, int count);

/**
 * @brief Gives the rectangle of a tile.
 * @param grid Grid.
 * @param scroll First row in view.
 * @param index Tile index.
 * @param rect Receives the rectangle relative to the picker.
 * @return false when the tile is scrolled out of view; rect is untouched then.
 */
bool picker_tile(const PickerGrid *grid, int scroll, int index, RECT *rect);

/**
 * @brief Finds the tile at a point.
 * @param grid Grid.
 * @param scroll First row in view.
 * @param x Point x relative to the picker.
 * @param y Point y relative to the picker.
 * @return Tile index, or -1 between tiles and outside.
 */
int picker_hit(const PickerGrid *grid, int scroll, int x, int y);

/**
 * @brief Moves the selection with the arrow keys, stopping at the edges.
 *
 * Moving up or down goes to the tile whose center is nearest.
 * @param grid Grid.
 * @param index Current tile.
 * @param dx -1, 0 or 1 tiles to the right.
 * @param dy -1, 0 or 1 rows down.
 * @return New tile.
 */
int picker_move(const PickerGrid *grid, int index, int dx, int dy);

/**
 * @brief Limits a scroll position to the rows that exist.
 * @param grid Grid.
 * @param scroll Wanted first row in view.
 * @return Valid first row in view.
 */
int picker_clamp_scroll(const PickerGrid *grid, int scroll);

/**
 * @brief Scrolls as little as possible to bring a tile into view.
 * @param grid Grid.
 * @param scroll First row in view.
 * @param index Tile that must be visible.
 * @return New first row in view.
 */
int picker_reveal(const PickerGrid *grid, int scroll, int index);

#endif
