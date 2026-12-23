/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "raster.h"

#include <emmintrin.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define POLYGON_SUBSAMPLES 4
#define SPAN_MARGIN 0.02f

/**
 * @brief Signed distance function evaluated at four pixel centers at once.
 * @param context Shape parameters.
 * @param x Pixel centers x in canvas coordinates.
 * @param y Pixel centers y in canvas coordinates.
 * @return Signed distances, negative inside the shape.
 */
typedef __m128 (*DistanceFunction)(const void *context, __m128 x, __m128 y);

/** @brief Parameters of a capsule with varying radius. */
typedef struct CapsuleShape {
    Point from;
    Point to;
    float radiusFrom;
    float radiusTo;
} CapsuleShape;

/** @brief Parameters of an ellipse centered at a point. */
typedef struct EllipseShape {
    Point center;
    float radiusX;
    float radiusY;
} EllipseShape;

/** @brief Parameters of a rounded rectangle given by center and half extents. */
typedef struct RectShape {
    Point center;
    float halfWidth;
    float halfHeight;
    float cornerRadius;
} RectShape;

/**
 * @brief Clamps a float to the unit interval.
 * @param value Input value.
 * @return Value limited to the range 0 to 1.
 */
static inline __attribute__((always_inline)) float clamp_unit(float value)
{
    return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

/**
 * @brief Clamps four floats to the unit interval.
 * @param value Input values.
 * @return Values limited to the range 0 to 1.
 */
static inline __attribute__((always_inline)) __m128 clamp_unit_four(__m128 value)
{
    return _mm_min_ps(_mm_max_ps(value, _mm_setzero_ps()), _mm_set1_ps(1.0f));
}

/**
 * @brief Length of four vectors.
 * @param x Horizontal components.
 * @param y Vertical components.
 * @return Lengths.
 */
static inline __attribute__((always_inline)) __m128 length_four(__m128 x, __m128 y)
{
    return _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(x, x), _mm_mul_ps(y, y)));
}

/**
 * @brief Distance from pixels to a capsule, minus the interpolated radius.
 * @param context CapsuleShape pointer.
 * @param x Pixels x.
 * @param y Pixels y.
 * @return Signed distances to the capsule boundary.
 */
static inline __attribute__((always_inline)) __m128 capsule_distance(const void *context, __m128 x, __m128 y)
{
    const CapsuleShape *shape = context;
    float lengthX = shape->to.x - shape->from.x;
    float lengthY = shape->to.y - shape->from.y;
    float lengthSquared = lengthX * lengthX + lengthY * lengthY;
    __m128 fromX = _mm_set1_ps(shape->from.x);
    __m128 fromY = _mm_set1_ps(shape->from.y);
    __m128 dx = _mm_set1_ps(lengthX);
    __m128 dy = _mm_set1_ps(lengthY);
    __m128 t = _mm_setzero_ps();
    if (lengthSquared > 0.0f) {
        __m128 along = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(x, fromX), dx), _mm_mul_ps(_mm_sub_ps(y, fromY), dy));
        t = clamp_unit_four(_mm_div_ps(along, _mm_set1_ps(lengthSquared)));
    }
    __m128 awayX = _mm_sub_ps(_mm_add_ps(fromX, _mm_mul_ps(dx, t)), x);
    __m128 awayY = _mm_sub_ps(_mm_add_ps(fromY, _mm_mul_ps(dy, t)), y);
    __m128 radius = _mm_add_ps(_mm_set1_ps(shape->radiusFrom),
                               _mm_mul_ps(_mm_set1_ps(shape->radiusTo - shape->radiusFrom), t));
    return _mm_sub_ps(length_four(awayX, awayY), radius);
}

/**
 * @brief Approximate signed distance to an ellipse.
 * @param context EllipseShape pointer.
 * @param x Pixels x.
 * @param y Pixels y.
 * @return Signed distances, accurate near the boundary.
 */
static inline __attribute__((always_inline)) __m128 ellipse_distance(const void *context, __m128 x, __m128 y)
{
    const EllipseShape *shape = context;
    __m128 radiusX = _mm_set1_ps(shape->radiusX);
    __m128 radiusY = _mm_set1_ps(shape->radiusY);
    __m128 nx = _mm_div_ps(_mm_sub_ps(x, _mm_set1_ps(shape->center.x)), radiusX);
    __m128 ny = _mm_div_ps(_mm_sub_ps(y, _mm_set1_ps(shape->center.y)), radiusY);
    __m128 k0 = length_four(nx, ny);
    __m128 k1 = length_four(_mm_div_ps(nx, radiusX), _mm_div_ps(ny, radiusY));
    __m128 distance = _mm_div_ps(_mm_mul_ps(k0, _mm_sub_ps(k0, _mm_set1_ps(1.0f))), k1);
    __m128 center = _mm_cmplt_ps(k1, _mm_set1_ps(1e-9f));
    __m128 deepest = _mm_sub_ps(_mm_setzero_ps(), _mm_min_ps(radiusX, radiusY));
    return _mm_or_ps(_mm_and_ps(center, deepest), _mm_andnot_ps(center, distance));
}

/**
 * @brief Signed distance to a rounded rectangle.
 * @param context RectShape pointer.
 * @param x Pixels x.
 * @param y Pixels y.
 * @return Signed distances to the boundary.
 */
static inline __attribute__((always_inline)) __m128 rect_distance(const void *context, __m128 x, __m128 y)
{
    const RectShape *shape = context;
    __m128 sign = _mm_set1_ps(-0.0f);
    __m128 zero = _mm_setzero_ps();
    __m128 radius = _mm_set1_ps(shape->cornerRadius);
    __m128 qx = _mm_sub_ps(_mm_andnot_ps(sign, _mm_sub_ps(x, _mm_set1_ps(shape->center.x))),
                           _mm_set1_ps(shape->halfWidth - shape->cornerRadius));
    __m128 qy = _mm_sub_ps(_mm_andnot_ps(sign, _mm_sub_ps(y, _mm_set1_ps(shape->center.y))),
                           _mm_set1_ps(shape->halfHeight - shape->cornerRadius));
    __m128 outside = length_four(_mm_max_ps(qx, zero), _mm_max_ps(qy, zero));
    return _mm_sub_ps(_mm_add_ps(outside, _mm_min_ps(_mm_max_ps(qx, qy), zero)), radius);
}

/**
 * @brief Finds the pixels of one row that lie so deep inside a shape that their coverage is known.
 * @param context Shape parameters.
 * @param yCenter Row center y in canvas coordinates.
 * @param threshold Inside distance beyond which a pixel is certain to be fully inside or outside the band.
 * @param first Receives the first certain pixel.
 * @param last Receives one past the last certain pixel; not greater than first when there is none.
 */
typedef void (*SpanFunction)(const void *context, float yCenter, float threshold, int *first, int *last);

/**
 * @brief Interior span of an ellipse row, from the guaranteed bound distance <= -(1 - k0) * min radius.
 * @param context EllipseShape pointer.
 * @param yCenter Row center y.
 * @param threshold Required inside distance.
 * @param first Receives the first certain pixel.
 * @param last Receives one past the last certain pixel.
 */
static inline __attribute__((always_inline)) void ellipse_span(const void *context, float yCenter,
                                                               float threshold, int *first, int *last)
{
    const EllipseShape *shape = context;
    *first = *last = 0;
    float smallest = shape->radiusX < shape->radiusY ? shape->radiusX : shape->radiusY;
    float limit = 1.0f - threshold / smallest;
    if (limit <= 0.0f) {
        return;
    }
    float ny = (yCenter - shape->center.y) / shape->radiusY;
    float rest = limit * limit - ny * ny;
    if (rest <= 0.0f) {
        return;
    }
    float reach = sqrtf(rest) * shape->radiusX;
    *first = (int)ceilf(shape->center.x - reach - 0.5f);
    *last = (int)floorf(shape->center.x + reach - 0.5f) + 1;
}

/**
 * @brief Interior span of a rounded rectangle row.
 * @param context RectShape pointer.
 * @param yCenter Row center y.
 * @param threshold Required inside distance.
 * @param first Receives the first certain pixel.
 * @param last Receives one past the last certain pixel.
 */
static inline __attribute__((always_inline)) void rect_span(const void *context, float yCenter,
                                                            float threshold, int *first, int *last)
{
    const RectShape *shape = context;
    *first = *last = 0;
    float qy = fabsf(yCenter - shape->center.y) - (shape->halfHeight - shape->cornerRadius);
    if (qy >= shape->cornerRadius - threshold) {
        return;
    }
    float reach = qy <= 0.0f ? shape->halfWidth - threshold : shape->halfWidth - shape->cornerRadius;
    if (reach <= 0.0f) {
        return;
    }
    *first = (int)ceilf(shape->center.x - reach - 0.5f);
    *last = (int)floorf(shape->center.x + reach - 0.5f) + 1;
}

/**
 * @brief Evaluates the distance field for a run of pixels of one row and keeps the maximum coverage; groups
 * that are already fully covered are skipped.
 * @param row Mask row pointer indexed by canvas x.
 * @param y Row in canvas coordinates.
 * @param from First pixel.
 * @param to One past the last pixel.
 * @param distance Distance function.
 * @param context Shape parameters.
 * @param strokeHalfWidth Half stroke width, or a negative value to fill the interior.
 * @param shadowBlur Blur distance for a shadow falloff, or zero for none.
 */
static inline __attribute__((always_inline)) void rasterize_run(uint8_t *row, int y, int from, int to,
                                                                DistanceFunction distance,
                                                                const void *context, float strokeHalfWidth,
                                                                float shadowBlur)
{
    __m128 half = _mm_set1_ps(0.5f);
    __m128 centerY = _mm_set1_ps((float)y + 0.5f);
    for (int x = from; x < to; x += 4) {
        size_t count = to - x < 4 ? (size_t)(to - x) : 4;
        uint32_t known = 0;
        if (count == 4) {
            memcpy(&known, row + x, 4);
        } else {
            memcpy(&known, row + x, count);
        }
        if (known == 0xFFFFFFFFu) {
            continue;
        }
        __m128i index = _mm_add_epi32(_mm_set1_epi32(x), _mm_setr_epi32(0, 1, 2, 3));
        __m128 d = distance(context, _mm_add_ps(_mm_cvtepi32_ps(index), half), centerY);
        __m128 cover;
        if (shadowBlur > 0.0f) {
            cover = clamp_unit_four(_mm_sub_ps(half, _mm_div_ps(d, _mm_set1_ps(shadowBlur))));
            cover = _mm_mul_ps(cover, cover);
        } else if (strokeHalfWidth >= 0.0f) {
            __m128 size = _mm_andnot_ps(_mm_set1_ps(-0.0f), d);
            cover = clamp_unit_four(_mm_sub_ps(_mm_set1_ps(strokeHalfWidth + 0.5f), size));
        } else {
            cover = clamp_unit_four(_mm_sub_ps(half, d));
        }
        __m128i value = _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(cover, _mm_set1_ps(255.0f)), half));
        value = _mm_packs_epi32(value, value);
        value = _mm_max_epu8(_mm_packus_epi16(value, value), _mm_cvtsi32_si128((int)known));
        known = (uint32_t)_mm_cvtsi128_si32(value);
        if (count == 4) {
            memcpy(row + x, &known, 4);
        } else {
            memcpy(row + x, &known, count);
        }
    }
}

/**
 * @brief Writes the maximum of the existing and new coverage over a pixel window.
 * @param mask Target mask.
 * @param left Window left in canvas coordinates.
 * @param top Window top in canvas coordinates.
 * @param right Window right (exclusive) in canvas coordinates.
 * @param bottom Window bottom (exclusive) in canvas coordinates.
 * @param distance Distance function.
 * @param span Interior span function that lets deep interior pixels skip the distance field, or NULL.
 * @param context Shape parameters for the distance function.
 * @param strokeHalfWidth Half stroke width, or a negative value to fill the interior.
 * @param shadowBlur Blur distance for a shadow falloff, or zero for none.
 */
static inline __attribute__((always_inline)) void rasterize_inline(Mask *mask, int left, int top, int right,
                                                                   int bottom, DistanceFunction distance,
                                                                   SpanFunction span, const void *context,
                                                                   float strokeHalfWidth, float shadowBlur)
{
    if (left < mask->x) {
        left = mask->x;
    }
    if (top < mask->y) {
        top = mask->y;
    }
    if (right > mask->x + mask->width) {
        right = mask->x + mask->width;
    }
    if (bottom > mask->y + mask->height) {
        bottom = mask->y + mask->height;
    }
    float threshold = (strokeHalfWidth >= 0.0f ? strokeHalfWidth + 0.5f : 0.5f) + SPAN_MARGIN;
    for (int y = top; y < bottom; y++) {
        uint8_t *row = mask->coverage + (size_t)(y - mask->y) * mask->width - mask->x;
        int skipFrom = right;
        int skipTo = right;
        if (span && shadowBlur <= 0.0f) {
            span(context, (float)y + 0.5f, threshold, &skipFrom, &skipTo);
            if (skipTo <= skipFrom) {
                skipFrom = skipTo = right;
            }
            skipFrom = skipFrom < left ? left : (skipFrom > right ? right : skipFrom);
            skipTo = skipTo < skipFrom ? skipFrom : (skipTo > right ? right : skipTo);
        }
        rasterize_run(row, y, left, skipFrom, distance, context, strokeHalfWidth, shadowBlur);
        if (strokeHalfWidth < 0.0f) {
            for (int x = skipFrom; x < skipTo; x++) {
                row[x] = 255;
            }
        }
        rasterize_run(row, y, skipTo, right, distance, context, strokeHalfWidth, shadowBlur);
    }
}

/**
 * @brief Adds one row of a filled capsule to a mask.
 * @param mask Target mask.
 * @param left First pixel in canvas coordinates; clipped to the mask.
 * @param right One past the last pixel; clipped to the mask.
 * @param y Row in canvas coordinates; must lie inside the mask.
 * @param shape Capsule.
 */
static void rasterize_capsule_row(Mask *mask, int left, int right, int y, const CapsuleShape *shape)
{
    left = left < mask->x ? mask->x : left;
    right = right > mask->x + mask->width ? mask->x + mask->width : right;
    uint8_t *row = mask->coverage + (size_t)(y - mask->y) * mask->width - mask->x;
    rasterize_run(row, y, left, right, capsule_distance, shape, -1.0f, 0.0f);
}

/**
 * @brief Rasterizes an ellipse distance field over a pixel window.
 * @param mask Target mask.
 * @param left Window left in canvas coordinates.
 * @param top Window top in canvas coordinates.
 * @param right Window right (exclusive) in canvas coordinates.
 * @param bottom Window bottom (exclusive) in canvas coordinates.
 * @param context EllipseShape pointer.
 * @param strokeHalfWidth Half stroke width, or a negative value to fill the interior.
 */
static void rasterize_ellipse(Mask *mask, int left, int top, int right, int bottom, const void *context,
                              float strokeHalfWidth)
{
    rasterize_inline(mask, left, top, right, bottom, ellipse_distance, ellipse_span, context, strokeHalfWidth,
                     0.0f);
}

/**
 * @brief Rasterizes a rounded rectangle distance field over a pixel window.
 * @param mask Target mask.
 * @param left Window left in canvas coordinates.
 * @param top Window top in canvas coordinates.
 * @param right Window right (exclusive) in canvas coordinates.
 * @param bottom Window bottom (exclusive) in canvas coordinates.
 * @param context RectShape pointer.
 * @param strokeHalfWidth Half stroke width, or a negative value to fill the interior.
 * @param shadowBlur Blur distance for a shadow falloff, or zero for none.
 */
static void rasterize_rect(Mask *mask, int left, int top, int right, int bottom, const void *context,
                           float strokeHalfWidth, float shadowBlur)
{
    rasterize_inline(mask, left, top, right, bottom, rect_distance, rect_span, context, strokeHalfWidth,
                     shadowBlur);
}

bool mask_create(Mask *mask, int x, int y, int width, int height)
{
    mask->coverage = NULL;
    mask->width = mask->height = 0;
    if (width <= 0 || height <= 0) {
        return false;
    }
    mask->coverage = calloc((size_t)width * height, 1);
    if (!mask->coverage) {
        return false;
    }
    mask->x = x;
    mask->y = y;
    mask->width = width;
    mask->height = height;
    return true;
}

void mask_destroy(Mask *mask)
{
    free(mask->coverage);
    mask->coverage = NULL;
    mask->width = mask->height = 0;
}

/**
 * @brief Finds the columns of a row that a capsule can reach.
 * @param shape Capsule to test.
 * @param reach Largest radius plus the soft edge.
 * @param centerY Center of the row.
 * @param left Receives the first column.
 * @param right Receives the column after the last one.
 * @return false when the capsule does not reach the row.
 */
static bool capsule_row_span(const CapsuleShape *shape, float reach, float centerY, int *left, int *right)
{
    Point from = shape->from;
    Point to = shape->to;
    float dy = to.y - from.y;
    float t0 = 0.0f;
    float t1 = 1.0f;
    if (fabsf(dy) > 1e-6f) {
        float a = (centerY - reach - from.y) / dy;
        float b = (centerY + reach - from.y) / dy;
        t0 = clamp_unit(a < b ? a : b);
        t1 = clamp_unit(a < b ? b : a);
        if ((a < 0.0f && b < 0.0f) || (a > 1.0f && b > 1.0f)) {
            return false;
        }
    } else if (fabsf(centerY - from.y) > reach) {
        return false;
    }
    float xa = from.x + (to.x - from.x) * t0;
    float xb = from.x + (to.x - from.x) * t1;
    *left = (int)floorf((xa < xb ? xa : xb) - reach);
    *right = (int)ceilf((xa < xb ? xb : xa) + reach);
    return true;
}

void mask_add_capsule(Mask *mask, Point from, Point to, float radiusFrom, float radiusTo)
{
    CapsuleShape shape = {from, to, radiusFrom, radiusTo};
    float reach = (radiusFrom > radiusTo ? radiusFrom : radiusTo) + 1.0f;
    if ((from.x > to.x ? from.x : to.x) + reach < (float)mask->x ||
        (from.x < to.x ? from.x : to.x) - reach > (float)(mask->x + mask->width)) {
        return;
    }
    float minY = (from.y < to.y ? from.y : to.y) - reach;
    float maxY = (from.y > to.y ? from.y : to.y) + reach;
    int top = (int)floorf(minY);
    int bottom = (int)ceilf(maxY);
    if (top < mask->y) {
        top = mask->y;
    }
    if (bottom > mask->y + mask->height) {
        bottom = mask->y + mask->height;
    }
    for (int y = top; y < bottom; y++) {
        int left;
        int right;
        if (capsule_row_span(&shape, reach, (float)y + 0.5f, &left, &right)) {
            rasterize_capsule_row(mask, left, right, y, &shape);
        }
    }
}

/** @brief Part of a pixel row between two polygon edges, relative to the mask. */
typedef struct Span {
    float from;
    float to;
} Span;

/**
 * @brief Finds where a horizontal line crosses a polygon.
 * @param points Polygon corners.
 * @param count Number of corners.
 * @param y Height of the line.
 * @param crossings Receives the x positions in ascending order; needs room for count values.
 * @return Number of crossings.
 */
static int polygon_crossings(const Point *points, int count, float y, float *crossings)
{
    int found = 0;
    for (int i = 0; i < count; i++) {
        Point a = points[i];
        Point b = points[i + 1 < count ? i + 1 : 0];
        if ((a.y <= y) == (b.y <= y)) {
            continue;
        }
        float value = a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x);
        int j = found++;
        for (; j > 0 && crossings[j - 1] > value; j--) {
            crossings[j] = crossings[j - 1];
        }
        crossings[j] = value;
    }
    return found;
}

/**
 * @brief Adds the length of a span to every pixel it covers, except those in a range known to be full.
 * @param accumulator Covered length per pixel.
 * @param width Number of pixels.
 * @param span Span, already limited to the mask.
 * @param fullFrom First pixel to leave out.
 * @param fullTo One past the last pixel to leave out.
 */
static void accumulate_span(float *accumulator, int width, Span span, int fullFrom, int fullTo)
{
    int first = (int)span.from;
    int last = (int)span.to;
    if (first == last) {
        accumulator[first] += span.to - span.from;
        return;
    }
    accumulator[first] += (float)(first + 1) - span.from;
    for (int x = first + 1; x < last; x++) {
        if (x == fullFrom && fullTo > fullFrom) {
            x = fullTo - 1;
            continue;
        }
        accumulator[x] += 1.0f;
    }
    if (last < width) {
        accumulator[last] += span.to - (float)last;
    }
}

/**
 * @brief Adds one row of a polygon to a mask.
 * @param row First pixel of the row.
 * @param width Number of pixels.
 * @param spans Spans of all subsample lines.
 * @param spanCount Number of spans.
 * @param simple true when every subsample line has exactly one span, so that the pixels inside all of them
 * are full.
 * @param accumulator Scratch of width zeros; zeros again on return.
 */
static void add_polygon_row(uint8_t *row, int width, const Span *spans, int spanCount, bool simple,
                            float *accumulator)
{
    int left = width;
    int right = 0;
    int fullFrom = 0;
    int fullTo = simple ? width : 0;
    for (int i = 0; i < spanCount; i++) {
        int first = (int)spans[i].from;
        int last = (int)spans[i].to;
        left = first < left ? first : left;
        right = last + 1 > right ? last + 1 : right;
        fullFrom = first + 1 > fullFrom ? first + 1 : fullFrom;
        fullTo = last < fullTo ? last : fullTo;
    }
    right = right > width ? width : right;
    fullTo = fullTo < fullFrom ? fullFrom : fullTo;
    for (int i = 0; i < spanCount; i++) {
        accumulate_span(accumulator, width, spans[i], fullFrom, fullTo);
    }
    for (int x = left; x < right; x++) {
        if (x == fullFrom && fullTo > fullFrom) {
            memset(row + fullFrom, 255, (size_t)(fullTo - fullFrom));
            x = fullTo - 1;
            continue;
        }
        float cover = accumulator[x] / (float)POLYGON_SUBSAMPLES;
        uint8_t value = (uint8_t)(clamp_unit(cover) * 255.0f + 0.5f);
        row[x] = value > row[x] ? value : row[x];
        accumulator[x] = 0.0f;
    }
}

void mask_add_polygon_fill(Mask *mask, const Point *points, int count)
{
    if (count < 3 || mask->width <= 0) {
        return;
    }
    float minY = points[0].y;
    float maxY = points[0].y;
    for (int i = 1; i < count; i++) {
        minY = points[i].y < minY ? points[i].y : minY;
        maxY = points[i].y > maxY ? points[i].y : maxY;
    }
    int top = (int)floorf(minY);
    int bottom = (int)ceilf(maxY);
    top = top < mask->y ? mask->y : top;
    bottom = bottom > mask->y + mask->height ? mask->y + mask->height : bottom;
    float *accumulator = calloc((size_t)mask->width, sizeof(float));
    float *crossings = malloc((size_t)count * sizeof(float));
    Span *spans = malloc((size_t)count * POLYGON_SUBSAMPLES * sizeof(Span));
    for (int y = top; accumulator && crossings && spans && y < bottom; y++) {
        int spanCount = 0;
        bool simple = true;
        for (int sub = 0; sub < POLYGON_SUBSAMPLES; sub++) {
            float sampleY = (float)y + ((float)sub + 0.5f) / (float)POLYGON_SUBSAMPLES;
            int found = polygon_crossings(points, count, sampleY, crossings);
            int before = spanCount;
            for (int i = 0; i + 1 < found; i += 2) {
                float from = crossings[i] - (float)mask->x;
                float to = crossings[i + 1] - (float)mask->x;
                from = from < 0.0f ? 0.0f : from;
                to = to > (float)mask->width ? (float)mask->width : to;
                if (to > from) {
                    spans[spanCount++] = (Span){from, to};
                }
            }
            simple = simple && spanCount == before + 1;
        }
        add_polygon_row(mask->coverage + (size_t)(y - mask->y) * mask->width, mask->width, spans, spanCount,
                        simple, accumulator);
    }
    free(accumulator);
    free(crossings);
    free(spans);
}

void mask_add_ellipse_fill(Mask *mask, Point center, float radiusX, float radiusY)
{
    EllipseShape shape = {center, radiusX, radiusY};
    rasterize_ellipse(mask, (int)floorf(center.x - radiusX - 1.0f), (int)floorf(center.y - radiusY - 1.0f),
                      (int)ceilf(center.x + radiusX + 1.0f), (int)ceilf(center.y + radiusY + 1.0f), &shape,
                      -1.0f);
}

void mask_add_ellipse_stroke(Mask *mask, Point center, float radiusX, float radiusY, float strokeWidth)
{
    EllipseShape shape = {center, radiusX, radiusY};
    float reach = strokeWidth * 0.5f + 1.0f;
    rasterize_ellipse(mask, (int)floorf(center.x - radiusX - reach), (int)floorf(center.y - radiusY - reach),
                      (int)ceilf(center.x + radiusX + reach), (int)ceilf(center.y + radiusY + reach), &shape,
                      strokeWidth * 0.5f);
}

/**
 * @brief Builds a RectShape from edges and clamps the corner radius.
 * @param left Left edge.
 * @param top Top edge.
 * @param width Width.
 * @param height Height.
 * @param cornerRadius Requested corner radius.
 * @return Rectangle shape with center and half extents.
 */
static RectShape make_rect(float left, float top, float width, float height, float cornerRadius)
{
    RectShape shape;
    shape.center.x = left + width * 0.5f;
    shape.center.y = top + height * 0.5f;
    shape.halfWidth = width * 0.5f;
    shape.halfHeight = height * 0.5f;
    float limit = shape.halfWidth < shape.halfHeight ? shape.halfWidth : shape.halfHeight;
    shape.cornerRadius = cornerRadius > limit ? limit : (cornerRadius < 0.0f ? 0.0f : cornerRadius);
    return shape;
}

void mask_add_rect_fill(Mask *mask, float left, float top, float width, float height, float cornerRadius)
{
    RectShape shape = make_rect(left, top, width, height, cornerRadius);
    rasterize_rect(mask, (int)floorf(left - 1.0f), (int)floorf(top - 1.0f), (int)ceilf(left + width + 1.0f),
                   (int)ceilf(top + height + 1.0f), &shape, -1.0f, 0.0f);
}

void mask_add_rect_stroke(Mask *mask, float left, float top, float width, float height, float cornerRadius,
                          float strokeWidth)
{
    RectShape shape = make_rect(left, top, width, height, cornerRadius);
    float reach = strokeWidth * 0.5f + 1.0f;
    rasterize_rect(mask, (int)floorf(left - reach), (int)floorf(top - reach),
                   (int)ceilf(left + width + reach), (int)ceilf(top + height + reach), &shape,
                   strokeWidth * 0.5f, 0.0f);
}

void mask_add_rect_shadow(Mask *mask, float left, float top, float width, float height, float cornerRadius,
                          float blur)
{
    RectShape shape = make_rect(left, top, width, height, cornerRadius);
    rasterize_rect(mask, (int)floorf(left - blur), (int)floorf(top - blur), (int)ceilf(left + width + blur),
                   (int)ceilf(top + height + blur), &shape, -1.0f, blur);
}

void mask_crop(Mask *mask, RECT area)
{
    int width = area.right - area.left;
    int height = area.bottom - area.top;
    const uint8_t *source =
        mask->coverage + (size_t)(area.top - mask->y) * mask->width + (area.left - mask->x);
    for (int y = 0; y < height; y++) {
        memmove(mask->coverage + (size_t)y * width, source + (size_t)y * mask->width, (size_t)width);
    }
    mask->x = area.left;
    mask->y = area.top;
    mask->width = width;
    mask->height = height;
}

void mask_blend(Canvas *canvas, const Mask *mask, Color color)
{
    canvas_blend_coverage(canvas, mask->x, mask->y, mask->coverage, mask->width, mask->height, color);
}
