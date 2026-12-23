/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file png.h
 * @brief Minimal PNG encoder: run-length deflate with fixed codes, no dependencies.
 */
#ifndef PENPANE_PNG_H
#define PENPANE_PNG_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Delivers one image row to the encoder.
 * @param user Opaque pointer given to png_encode.
 * @param y Row index; rows are asked for once each, from top to bottom.
 * @param rgba Receives width * 4 bytes of straight-alpha pixels; aligned for 32-bit access.
 */
typedef void (*PngRowSource)(void *user, int y, uint8_t *rgba);

/**
 * @brief Encodes an image as PNG while holding only two of its rows, so that memory follows the compressed
 * size.
 * @param width Image width, at least 1.
 * @param height Image height, at least 1.
 * @param source Called for every row.
 * @param user Opaque pointer forwarded to the source.
 * @param size Receives the PNG size in bytes.
 * @return Newly allocated PNG data to release with free, or NULL.
 */
uint8_t *png_encode(int width, int height, PngRowSource source, void *user, size_t *size);

#endif
