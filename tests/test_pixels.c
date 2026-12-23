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

int main(void)
{
    test_capsules_match_reference();
    printf("pixel tests passed\n");
    return 0;
}
