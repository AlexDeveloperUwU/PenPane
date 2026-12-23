/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_pixels.c
 * @brief Checks the shortcuts of the drawing code against plain reference versions, pixel by pixel.
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/canvas.h"
#include "../src/element.h"
#include "../src/hatch.h"
#include "../src/pen.h"
#include "../src/raster.h"

#define SIDE 160

/**
 * @brief Repeatable pseudo-random number.
 * @param state Generator state, updated.
 * @param limit Exclusive upper bound.
 * @return Value in 0 to limit - 1.
 */
static int next_random(uint32_t *state, int limit)
{
    *state = *state * 1664525u + 1013904223u;
    return (int)((*state >> 8) % (uint32_t)limit);
}

/**
 * @brief Coverage of a pixel by one capsule, straight from the definition.
 * @return Coverage in 0 to 255.
 */
static uint8_t capsule_reference(Point from, Point to, float radiusFrom, float radiusTo, float x, float y)
{
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float lengthSquared = dx * dx + dy * dy;
    float t = lengthSquared > 0.0f ? ((x - from.x) * dx + (y - from.y) * dy) / lengthSquared : 0.0f;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    float px = from.x + dx * t - x;
    float py = from.y + dy * t - y;
    float cover = 0.5f - (sqrtf(px * px + py * py) - (radiusFrom + (radiusTo - radiusFrom) * t));
    cover = cover < 0.0f ? 0.0f : (cover > 1.0f ? 1.0f : cover);
    return (uint8_t)(cover * 255.0f + 0.5f);
}

/**
 * @brief Overlapping capsules, some partly or fully outside the mask, keep the highest coverage per pixel.
 */
static void test_capsules_match_reference(void)
{
    uint32_t seed = 1;
    static uint8_t expected[SIDE * SIDE];
    for (int round = 0; round < 60; round++) {
        Mask mask;
        assert(mask_create(&mask, -20, 10, SIDE, SIDE));
        memset(expected, 0, sizeof expected);
        for (int i = 0; i < 12; i++) {
            Point from = {(float)next_random(&seed, 2400) / 10.0f - 60.0f,
                          (float)next_random(&seed, 2400) / 10.0f - 30.0f};
            Point to = {from.x + (float)next_random(&seed, 400) / 10.0f - 20.0f,
                        from.y + (float)next_random(&seed, 400) / 10.0f - 20.0f};
            if (i % 5 == 0) {
                to = from;
            }
            float radiusFrom = (float)next_random(&seed, 120) / 10.0f;
            float radiusTo = radiusFrom * 0.8f;
            mask_add_capsule(&mask, from, to, radiusFrom, radiusTo);
            for (int y = 0; y < SIDE; y++) {
                for (int x = 0; x < SIDE; x++) {
                    uint8_t cover = capsule_reference(from, to, radiusFrom, radiusTo,
                                                      (float)(x + mask.x) + 0.5f, (float)(y + mask.y) + 0.5f);
                    uint8_t *best = &expected[y * SIDE + x];
                    *best = cover > *best ? cover : *best;
                }
            }
        }
        assert(memcmp(expected, mask.coverage, sizeof expected) == 0);
        mask_destroy(&mask);
    }
}

/**
 * @brief Builds a wandering stroke whose pressure varies.
 * @param seed Generator state.
 * @param points Number of points.
 * @return Element to release with element_free.
 */
static Element random_stroke(uint32_t *seed, int points)
{
    Style style = style_default();
    style.width = 1 + next_random(seed, 8);
    Element stroke = element_make(ELEMENT_PEN, &style);
    PenPoint at = {(float)next_random(seed, SIDE), (float)next_random(seed, SIDE), 0.5f};
    for (int i = 0; i < points; i++) {
        assert(element_add_point(&stroke, at));
        at.x += (float)next_random(seed, 200) / 10.0f - 10.0f;
        at.y += (float)next_random(seed, 200) / 10.0f - 10.0f;
        at.pressure = (float)next_random(seed, 101) / 100.0f;
    }
    return stroke;
}

/**
 * @brief Pen segment sink that draws into a mask.
 */
static void sink_mask(void *user, Point from, Point to, float radiusFrom, float radiusTo)
{
    mask_add_capsule(user, from, to, radiusFrom, radiusTo);
}

/**
 * @brief No pixel of a stroke lies outside its ink bounds, also after moving and resizing it.
 */
static void test_ink_stays_in_bounds(void)
{
    uint32_t seed = 2;
    for (int round = 0; round < 300; round++) {
        Element stroke = random_stroke(&seed, 1 + round % 12);
        if (round % 3 == 1) {
            element_translate(&stroke, 13.5f, -7.25f);
        } else if (round % 3 == 2) {
            FloatRect box = element_box(&stroke);
            FloatRect target = {box.right + 5.0f, box.top, box.left, box.bottom + 20.0f};
            element_remap(&stroke, box, target);
        }
        Mask mask;
        assert(mask_create(&mask, -SIDE, -SIDE, 3 * SIDE, 3 * SIDE));
        pen_emit(&stroke, 0, NULL, sink_mask, &mask);
        RECT bounds = element_ink_bounds(&stroke);
        for (int y = 0; y < mask.height; y++) {
            for (int x = 0; x < mask.width; x++) {
                POINT at = {x + mask.x, y + mask.y};
                assert(mask.coverage[y * mask.width + x] == 0 || PtInRect(&bounds, at));
            }
        }
        mask_destroy(&mask);
        element_free(&stroke);
    }
}

/**
 * @brief Leaving out the groups away from a rectangle does not change the pixels inside it.
 */
static void test_clipped_stroke_matches_full(void)
{
    uint32_t seed = 3;
    for (int round = 0; round < 300; round++) {
        Element stroke = random_stroke(&seed, 2 + round % 40);
        int left = next_random(&seed, SIDE);
        int top = next_random(&seed, SIDE);
        RECT clip = {left, top, left + 1 + next_random(&seed, 60), top + 1 + next_random(&seed, 60)};
        Mask full;
        Mask clipped;
        assert(mask_create(&full, clip.left, clip.top, clip.right - clip.left, clip.bottom - clip.top));
        assert(mask_create(&clipped, clip.left, clip.top, clip.right - clip.left, clip.bottom - clip.top));
        pen_emit(&stroke, 0, NULL, sink_mask, &full);
        pen_emit(&stroke, 0, &clip, sink_mask, &clipped);
        assert(memcmp(full.coverage, clipped.coverage, (size_t)full.width * full.height) == 0);
        mask_destroy(&full);
        mask_destroy(&clipped);
        element_free(&stroke);
    }
}

/**
 * @brief Blending matches the per-channel formula for every coverage and many colors, alphas and run lengths.
 */
static void test_blend_matches_reference(void)
{
    uint32_t seed = 4;
    static uint8_t coverage[256 * 3];
    for (int i = 0; i < 256 * 3; i++) {
        coverage[i] = (uint8_t)(i < 256 ? i : (next_random(&seed, 3) ? 255 * next_random(&seed, 2) : i * 5));
    }
    Canvas canvas;
    assert(canvas_create(&canvas, 256, 3));
    for (int round = 0; round < 4000; round++) {
        uint32_t before[256 * 3];
        for (int i = 0; i < 256 * 3; i++) {
            before[i] = (uint32_t)next_random(&seed, 1 << 24) << 8 ^ (uint32_t)next_random(&seed, 1 << 24);
        }
        memcpy(canvas.pixels, before, sizeof before);
        Color color = (uint32_t)(round % 256) << 24 | (uint32_t)next_random(&seed, 1 << 24);
        int shift = round % 7 - 3;
        canvas_blend_coverage(&canvas, shift, 0, coverage, 256, 3, color);
        for (int i = 0; i < 256 * 3; i++) {
            int x = i % 256 - shift;
            uint32_t cover = x < 0 || x > 255 ? 0 : coverage[i / 256 * 256 + x];
            uint32_t alpha = cover * (color >> 24) / 255;
            uint32_t expected = 0;
            for (int bit = 0; bit < 32; bit += 8) {
                uint32_t source = bit == 24 ? 255 : (color >> bit) & 0xFF;
                expected |= (source * alpha + ((before[i] >> bit) & 0xFF) * (255 - alpha)) / 255 << bit;
            }
            assert(canvas.pixels[i] == expected);
        }
    }
    canvas_destroy(&canvas);
}

/**
 * @brief Coverage of one pixel row of a polygon, summed over four lines per row straight from the definition.
 */
static void polygon_reference(uint8_t *row, int left, int width, int y, const Point *points, int count)
{
    static float covered[SIDE];
    memset(covered, 0, sizeof covered);
    for (int sub = 0; sub < 4; sub++) {
        float line = (float)y + ((float)sub + 0.5f) / 4.0f;
        float crossings[16];
        int found = 0;
        for (int i = 0; i < count; i++) {
            Point a = points[i];
            Point b = points[(i + 1) % count];
            if ((a.y <= line) != (b.y <= line)) {
                crossings[found++] = a.x + (line - a.y) / (b.y - a.y) * (b.x - a.x);
            }
        }
        for (int i = 0; i < found; i++) {
            for (int j = i + 1; j < found; j++) {
                if (crossings[j] < crossings[i]) {
                    float swap = crossings[i];
                    crossings[i] = crossings[j];
                    crossings[j] = swap;
                }
            }
        }
        for (int i = 0; i + 1 < found; i += 2) {
            float from = fmaxf(crossings[i] - (float)left, 0.0f);
            float to = fminf(crossings[i + 1] - (float)left, (float)width);
            for (int x = 0; x < width && to > from; x++) {
                float start = from > (float)x ? from : (float)x;
                float end = to < (float)(x + 1) ? to : (float)(x + 1);
                covered[x] += end > start ? end - start : 0.0f;
            }
        }
    }
    for (int x = 0; x < width; x++) {
        row[x] = (uint8_t)(fminf(covered[x] / 4.0f, 1.0f) * 255.0f + 0.5f);
    }
}

/**
 * @brief Convex, concave and self-crossing polygons, some partly outside the mask, match the reference.
 */
static void test_polygons_match_reference(void)
{
    uint32_t seed = 5;
    for (int round = 0; round < 600; round++) {
        Point points[9];
        int count = 3 + round % 7;
        for (int i = 0; i < count; i++) {
            points[i] = (Point){(float)next_random(&seed, 2400) / 10.0f - 60.0f,
                                (float)next_random(&seed, 2400) / 10.0f - 30.0f};
        }
        Mask mask;
        assert(mask_create(&mask, -20, 10, SIDE, SIDE));
        mask_add_polygon_fill(&mask, points, count);
        for (int y = 0; y < SIDE; y++) {
            uint8_t expected[SIDE];
            polygon_reference(expected, mask.x, SIDE, y + mask.y, points, count);
            assert(memcmp(expected, mask.coverage + y * SIDE, SIDE) == 0);
        }
        mask_destroy(&mask);
    }
}

/**
 * @brief Coverage of parallel lines at a signed distance, straight from the definition.
 */
static float line_reference(float distance, float gap, float half)
{
    float offset = distance - gap * floorf(distance / gap);
    float cover = half + 0.5f - (offset < gap - offset ? offset : gap - offset);
    return cover < 0.0f ? 0.0f : (cover > 1.0f ? 1.0f : cover);
}

/**
 * @brief Hatched masks match the reference for both patterns, many widths, origins and row lengths.
 */
static void test_hatch_matches_reference(void)
{
    uint32_t seed = 6;
    for (int round = 0; round < 300; round++) {
        Mask mask;
        assert(mask_create(&mask, next_random(&seed, 300) - 150, next_random(&seed, 300) - 150,
                           1 + next_random(&seed, SIDE), 40));
        int count = mask.width * mask.height;
        uint8_t *before = malloc((size_t)count);
        assert(before);
        for (int i = 0; i < count; i++) {
            before[i] = (uint8_t)next_random(&seed, 256);
        }
        memcpy(mask.coverage, before, (size_t)count);
        Point origin = {(float)next_random(&seed, 3000) / 7.0f - 200.0f,
                        (float)next_random(&seed, 3000) / 7.0f - 200.0f};
        float width = (float)(1 + round % 9);
        bool crossed = round % 2 == 0;
        mask_apply_hatch(&mask, origin, crossed ? FILL_STYLE_CROSS_HATCH : FILL_STYLE_HACHURE, width);
        float gap = fmaxf(width * 4.0f, 8.0f);
        float half = fmaxf(width, 1.5f) * 0.5f;
        for (int i = 0; i < count; i++) {
            float x = (float)(mask.x + i % mask.width) + 0.5f - origin.x;
            float y = (float)(mask.y + i / mask.width) + 0.5f - origin.y;
            float stripe = line_reference((x + y) * 0.70710678f, gap, half);
            stripe = crossed ? fmaxf(stripe, line_reference((x - y) * 0.70710678f, gap, half)) : stripe;
            assert(mask.coverage[i] == (uint8_t)lroundf((float)before[i] * stripe));
        }
        free(before);
        mask_destroy(&mask);
    }
}

/**
 * @brief Signed distance to a rounded rectangle, straight from the definition.
 */
static float rect_reference(FloatRect box, float radius, float x, float y)
{
    float halfWidth = (box.right - box.left) * 0.5f;
    float halfHeight = (box.bottom - box.top) * 0.5f;
    float qx = fabsf(x - (box.left + halfWidth)) - (halfWidth - radius);
    float qy = fabsf(y - (box.top + halfHeight)) - (halfHeight - radius);
    float outsideX = qx > 0.0f ? qx : 0.0f;
    float outsideY = qy > 0.0f ? qy : 0.0f;
    float inside = qx > qy ? qx : qy;
    return sqrtf(outsideX * outsideX + outsideY * outsideY) + (inside < 0.0f ? inside : 0.0f) - radius;
}

/**
 * @brief Approximate signed distance to an ellipse, straight from the definition.
 */
static float ellipse_reference(FloatRect box, float x, float y)
{
    float radiusX = (box.right - box.left) * 0.5f;
    float radiusY = (box.bottom - box.top) * 0.5f;
    float nx = (x - (box.left + radiusX)) / radiusX;
    float ny = (y - (box.top + radiusY)) / radiusY;
    float k0 = sqrtf(nx * nx + ny * ny);
    float k1 = sqrtf(nx / radiusX * (nx / radiusX) + ny / radiusY * (ny / radiusY));
    return k1 < 1e-9f ? -(radiusX < radiusY ? radiusX : radiusY) : k0 * (k0 - 1.0f) / k1;
}

/**
 * @brief Filled and stroked ellipses and rounded rectangles, and shadows, match their references. The ellipse
 * distance is an approximation that is only used near the outline, so nothing is drawn beyond its reach.
 */
static void test_shapes_match_reference(void)
{
    uint32_t seed = 7;
    for (int round = 0; round < 1000; round++) {
        float left = (float)next_random(&seed, 300) * 0.5f - 60.0f;
        float top = (float)next_random(&seed, 300) * 0.5f - 30.0f;
        float width = 2.0f + (float)next_random(&seed, 300) * 0.5f;
        float height = 2.0f + (float)next_random(&seed, 300) * 0.5f;
        FloatRect box = {left, top, left + width, top + height};
        Point center = {left + width * 0.5f, top + height * 0.5f};
        float radius = (width < height ? width : height) * 0.25f;
        float stroke = 1.0f + (float)(round % 13);
        int kind = round % 5;
        Mask mask;
        assert(mask_create(&mask, -20, 10, SIDE, SIDE));
        if (kind == 0) {
            mask_add_ellipse_fill(&mask, center, width * 0.5f, height * 0.5f);
        } else if (kind == 1) {
            mask_add_ellipse_stroke(&mask, center, width * 0.5f, height * 0.5f, stroke);
        } else if (kind == 2) {
            mask_add_rect_fill(&mask, left, top, width, height, radius);
        } else if (kind == 3) {
            mask_add_rect_stroke(&mask, left, top, width, height, radius, stroke);
        } else {
            mask_add_rect_shadow(&mask, left, top, width, height, radius, stroke);
        }
        for (int i = 0; i < SIDE * SIDE; i++) {
            float x = (float)(i % SIDE + mask.x) + 0.5f;
            float y = (float)(i / SIDE + mask.y) + 0.5f;
            float d = kind < 2 ? ellipse_reference(box, x, y) : rect_reference(box, radius, x, y);
            float cover =
                kind == 4 ? 0.5f - d / stroke : (kind % 2 == 1 ? stroke * 0.5f + 0.5f - fabsf(d) : 0.5f - d);
            cover = cover < 0.0f ? 0.0f : (cover > 1.0f ? 1.0f : cover);
            cover = kind == 4 ? cover * cover : cover;
            float reach = kind == 1 ? stroke * 0.5f + 1.0f : 1.0f;
            if (kind < 2 && (x < floorf(box.left - reach) || x > ceilf(box.right + reach) ||
                             y < floorf(box.top - reach) || y > ceilf(box.bottom + reach))) {
                cover = 0.0f;
            }
            assert(mask.coverage[i] == (uint8_t)(cover * 255.0f + 0.5f));
        }
        mask_destroy(&mask);
    }
}

int main(void)
{
    test_capsules_match_reference();
    test_ink_stays_in_bounds();
    test_clipped_stroke_matches_full();
    test_blend_matches_reference();
    test_polygons_match_reference();
    test_hatch_matches_reference();
    test_shapes_match_reference();
    printf("pixel tests passed\n");
    return 0;
}
