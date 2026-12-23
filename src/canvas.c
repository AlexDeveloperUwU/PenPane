/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "canvas.h"

#include <emmintrin.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Converts a straight-alpha color to a premultiplied pixel value.
 * @param color Straight-alpha color.
 * @return Premultiplied 0xAARRGGBB pixel.
 */
static uint32_t premultiply(Color color)
{
    uint32_t alpha = color >> 24;
    uint32_t red = ((color >> 16) & 0xFF) * alpha / 255;
    uint32_t green = ((color >> 8) & 0xFF) * alpha / 255;
    uint32_t blue = (color & 0xFF) * alpha / 255;
    return (alpha << 24) | (red << 16) | (green << 8) | blue;
}

BITMAPINFOHEADER canvas_dib_header(int width, int height)
{
    BITMAPINFOHEADER header = {0};
    header.biSize = sizeof header;
    header.biWidth = width;
    header.biHeight = height;
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    return header;
}

bool canvas_create(Canvas *canvas, int width, int height)
{
    memset(canvas, 0, sizeof *canvas);
    BITMAPINFO info = {0};
    info.bmiHeader = canvas_dib_header(width, -height);

    void *bits = NULL;
    canvas->bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!canvas->bitmap) {
        return false;
    }
    canvas->dc = CreateCompatibleDC(NULL);
    if (!canvas->dc) {
        DeleteObject(canvas->bitmap);
        memset(canvas, 0, sizeof *canvas);
        return false;
    }
    canvas->previousBitmap = SelectObject(canvas->dc, canvas->bitmap);
    canvas->pixels = bits;
    canvas->width = width;
    canvas->height = height;
    return true;
}

void canvas_destroy(Canvas *canvas)
{
    if (canvas->dc) {
        SelectObject(canvas->dc, canvas->previousBitmap);
        DeleteDC(canvas->dc);
    }
    if (canvas->bitmap) {
        DeleteObject(canvas->bitmap);
    }
    memset(canvas, 0, sizeof *canvas);
}

/**
 * @brief Sets a run of pixels, writing only the blocks that differ: most of a repainted area usually has the
 * color already, and reading it is cheaper than writing it back to memory.
 * @param row First pixel.
 * @param count Number of pixels.
 * @param value Premultiplied pixel value.
 */
static void fill_row(uint32_t *row, int count, uint32_t value)
{
    __m128i fill = _mm_set1_epi32((int)value);
    int x = 0;
    for (; x + 16 <= count; x += 16) {
        __m128i *block = (__m128i *)(void *)(row + x);
        __m128i same = _mm_cmpeq_epi32(_mm_loadu_si128(block), fill);
        for (int i = 1; i < 4; i++) {
            same = _mm_and_si128(same, _mm_cmpeq_epi32(_mm_loadu_si128(block + i), fill));
        }
        if (_mm_movemask_epi8(same) != 0xFFFF) {
            for (int i = 0; i < 4; i++) {
                _mm_storeu_si128(block + i, fill);
            }
        }
    }
    for (; x < count; x++) {
        row[x] = value;
    }
}

void canvas_fill(Canvas *canvas, const RECT *area, Color color)
{
    int left = area->left - canvas->originX;
    int top = area->top - canvas->originY;
    int right = area->right - canvas->originX;
    int bottom = area->bottom - canvas->originY;
    left = left < 0 ? 0 : left;
    top = top < 0 ? 0 : top;
    right = right > canvas->width ? canvas->width : right;
    bottom = bottom > canvas->height ? canvas->height : bottom;
    uint32_t value = premultiply(color);
    for (int y = top; y < bottom && left < right; y++) {
        fill_row(canvas->pixels + (size_t)y * canvas->width + left, right - left, value);
    }
}

/**
 * @brief Blends two pixels held as 16-bit channels; every step stays below 65536, so nothing is rounded.
 * @param target Current pixels.
 * @param source Color with its alpha channel set to 255.
 * @param alpha Source alpha of each pixel in all of its channels.
 * @return Blended channels, identical to (source * alpha + target * (255 - alpha)) / 255.
 */
static inline __m128i blend_channels(__m128i target, __m128i source, __m128i alpha)
{
    __m128i inverse = _mm_sub_epi16(_mm_set1_epi16(255), alpha);
    __m128i sum = _mm_add_epi16(_mm_mullo_epi16(source, alpha), _mm_mullo_epi16(target, inverse));
    return _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(sum, _mm_set1_epi16(1)), _mm_srli_epi16(sum, 8)), 8);
}

/**
 * @brief Blends four neighboring pixels.
 * @param row First pixel.
 * @param cover Coverage of the four pixels, one byte each.
 * @param solid Color with its alpha channel set to 255.
 * @param colorAlpha Alpha of the color.
 */
static inline void blend_four(uint32_t *row, uint32_t cover, uint32_t solid, uint32_t colorAlpha)
{
    __m128i zero = _mm_setzero_si128();
    __m128i wide = _mm_unpacklo_epi8(_mm_cvtsi32_si128((int)cover), zero);
    __m128i scaled = _mm_mullo_epi16(wide, _mm_set1_epi16((short)colorAlpha));
    __m128i alpha =
        _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(scaled, _mm_set1_epi16(1)), _mm_srli_epi16(scaled, 8)), 8);
    alpha = _mm_unpacklo_epi16(alpha, alpha);
    __m128i source = _mm_unpacklo_epi8(_mm_set1_epi32((int)solid), zero);
    __m128i target = _mm_loadu_si128((const __m128i *)(const void *)row);
    __m128i low = blend_channels(_mm_unpacklo_epi8(target, zero), source, _mm_unpacklo_epi32(alpha, alpha));
    __m128i high = blend_channels(_mm_unpackhi_epi8(target, zero), source, _mm_unpackhi_epi32(alpha, alpha));
    _mm_storeu_si128((__m128i *)(void *)row, _mm_packus_epi16(low, high));
}

/**
 * @brief Blends one pixel.
 * @param target Current pixel.
 * @param cover Coverage of the pixel.
 * @param solid Color with its alpha channel set to 255.
 * @param colorAlpha Alpha of the color.
 * @return Blended pixel.
 */
static inline uint32_t blend_one(uint32_t target, uint32_t cover, uint32_t solid, uint32_t colorAlpha)
{
    uint32_t alpha = cover * colorAlpha / 255;
    uint32_t inverse = 255 - alpha;
    uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        result |= (((solid >> shift) & 0xFF) * alpha + ((target >> shift) & 0xFF) * inverse) / 255 << shift;
    }
    return result;
}

/**
 * @brief Blends a color onto a run of pixels, passing over uncovered groups.
 * @param row First pixel of the run.
 * @param cover Coverage of each pixel.
 * @param count Number of pixels.
 * @param color Straight-alpha color.
 */
static void blend_row(uint32_t *row, const uint8_t *cover, int count, Color color)
{
    uint32_t solid = color | 0xFF000000u;
    uint32_t colorAlpha = color >> 24;
    int x = 0;
    while (x + 16 <= count) {
        __m128i group = _mm_loadu_si128((const __m128i *)(const void *)(cover + x));
        if (_mm_movemask_epi8(_mm_cmpeq_epi8(group, _mm_setzero_si128())) == 0xFFFF) {
            x += 16;
            continue;
        }
        for (int end = x + 16; x < end; x += 4) {
            uint32_t four;
            memcpy(&four, cover + x, sizeof four);
            if (four != 0) {
                blend_four(row + x, four, solid, colorAlpha);
            }
        }
    }
    for (; x < count; x++) {
        row[x] = blend_one(row[x], cover[x], solid, colorAlpha);
    }
}

void canvas_blend_coverage(Canvas *canvas, int originX, int originY, const uint8_t *coverage, int maskWidth,
                           int maskHeight, Color color)
{
    originX -= canvas->originX;
    originY -= canvas->originY;
    int first = originX < 0 ? -originX : 0;
    int last = originX + maskWidth > canvas->width ? canvas->width - originX : maskWidth;

    for (int my = 0; my < maskHeight; my++) {
        int y = originY + my;
        if (y < 0 || y >= canvas->height) {
            continue;
        }
        uint32_t *row = canvas->pixels + (size_t)y * canvas->width + originX;
        if (first < last) {
            blend_row(row + first, coverage + (size_t)my * maskWidth + first, last - first, color);
        }
    }
}

void canvas_scroll(Canvas *canvas, int dx, int dy)
{
    int w = canvas->width;
    int h = canvas->height;
    if (abs(dx) >= w || abs(dy) >= h) {
        return;
    }
    int copyW = w - abs(dx);
    int srcX = dx > 0 ? dx : 0;
    int dstX = dx > 0 ? 0 : -dx;
    int rows = h - abs(dy);
    for (int i = 0; i < rows; i++) {
        int dstY = dy > 0 ? i : h - 1 - i;
        int srcY = dstY + dy;
        memmove(canvas->pixels + (size_t)dstY * w + dstX, canvas->pixels + (size_t)srcY * w + srcX,
                (size_t)copyW * sizeof *canvas->pixels);
    }
}

RECT canvas_area(const Canvas *canvas)
{
    RECT area = {canvas->originX, canvas->originY, canvas->originX + canvas->width,
                 canvas->originY + canvas->height};
    return area;
}
