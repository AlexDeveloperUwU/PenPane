/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "hatch.h"

#include <emmintrin.h>
#include <string.h>

#define HATCH_GAP_PER_WIDTH 4.0f
#define HATCH_MIN_GAP 8.0f
#define HATCH_MIN_THICKNESS 1.5f
#define HATCH_THICKNESS_PER_WIDTH 1.0f
#define INV_SQRT2 0.70710678f

/** @brief Pattern of parallel lines. */
typedef struct Lines {
    float gap;
    float half;
} Lines;

/**
 * @brief Coverage of one family of parallel lines at four points.
 * @param distance Signed positions across the lines, in pixels.
 * @param lines Distance between neighbouring lines and half of their thickness.
 * @return Coverage from 0 to 1, antialiased over one pixel.
 */
static inline __m128 line_coverage(__m128 distance, const Lines *lines)
{
    __m128 one = _mm_set1_ps(1.0f);
    __m128 gap = _mm_set1_ps(lines->gap);
    __m128 turns = _mm_div_ps(distance, gap);
    __m128 whole = _mm_cvtepi32_ps(_mm_cvttps_epi32(turns));
    whole = _mm_sub_ps(whole, _mm_and_ps(_mm_cmpgt_ps(whole, turns), one));
    __m128 offset = _mm_sub_ps(distance, _mm_mul_ps(gap, whole));
    __m128 nearest = _mm_min_ps(offset, _mm_sub_ps(gap, offset));
    __m128 coverage = _mm_sub_ps(_mm_set1_ps(lines->half + 0.5f), nearest);
    return _mm_min_ps(_mm_max_ps(coverage, _mm_setzero_ps()), one);
}

/**
 * @brief Scales four mask values by the pattern, rounding halves up.
 * @param cover Mask values, one byte each.
 * @param x Positions of the pixel centers from the pattern origin.
 * @param y Row position from the pattern origin.
 * @param lines Line pattern.
 * @param crossed true to add the lines of the other direction.
 * @return Scaled mask values.
 */
static inline uint32_t hatch_four(uint32_t cover, __m128 x, __m128 y, const Lines *lines, bool crossed)
{
    __m128 diagonal = _mm_set1_ps(INV_SQRT2);
    __m128 stripe = line_coverage(_mm_mul_ps(_mm_add_ps(x, y), diagonal), lines);
    if (crossed) {
        stripe = _mm_max_ps(stripe, line_coverage(_mm_mul_ps(_mm_sub_ps(x, y), diagonal), lines));
    }
    __m128i zero = _mm_setzero_si128();
    __m128i wide = _mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)cover), zero), zero);
    __m128 value = _mm_mul_ps(_mm_cvtepi32_ps(wide), stripe);
    __m128i whole = _mm_cvttps_epi32(value);
    __m128 rest = _mm_sub_ps(value, _mm_cvtepi32_ps(whole));
    whole = _mm_sub_epi32(whole, _mm_castps_si128(_mm_cmpge_ps(rest, _mm_set1_ps(0.5f))));
    whole = _mm_packs_epi32(whole, whole);
    return (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(whole, whole));
}

void mask_apply_hatch(Mask *mask, Point origin, FillStyle fillStyle, float strokeWidth)
{
    if (fillStyle == FILL_STYLE_SOLID) {
        return;
    }
    float gap = strokeWidth * HATCH_GAP_PER_WIDTH;
    float thickness = strokeWidth * HATCH_THICKNESS_PER_WIDTH;
    Lines lines = {gap < HATCH_MIN_GAP ? HATCH_MIN_GAP : gap,
                   (thickness < HATCH_MIN_THICKNESS ? HATCH_MIN_THICKNESS : thickness) * 0.5f};
    for (int row = 0; row < mask->height; row++) {
        __m128 y = _mm_set1_ps((float)(mask->y + row) + 0.5f - origin.y);
        uint8_t *line = mask->coverage + (size_t)row * (size_t)mask->width;
        for (int column = 0; column < mask->width; column += 4) {
            size_t count = mask->width - column < 4 ? (size_t)(mask->width - column) : 4;
            uint32_t cover = 0;
            memcpy(&cover, line + column, count);
            if (cover == 0) {
                continue;
            }
            __m128i index = _mm_add_epi32(_mm_set1_epi32(mask->x + column), _mm_setr_epi32(0, 1, 2, 3));
            __m128 x =
                _mm_sub_ps(_mm_add_ps(_mm_cvtepi32_ps(index), _mm_set1_ps(0.5f)), _mm_set1_ps(origin.x));
            cover = hatch_four(cover, x, y, &lines, fillStyle == FILL_STYLE_CROSS_HATCH);
            memcpy(line + column, &cover, count);
        }
    }
}
