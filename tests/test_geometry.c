/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "../src/geometry.h"
#include "../src/grow.h"

/**
 * @brief Rectangles that only touch or are apart do not intersect; overlapping ones return the overlap.
 */
static void test_intersect(void)
{
    RECT result;
    assert(rect_intersect((RECT){0, 0, 10, 10}, (RECT){5, 5, 20, 20}, &result));
    assert(result.left == 5 && result.top == 5 && result.right == 10 && result.bottom == 10);
    assert(!rect_intersect((RECT){0, 0, 10, 10}, (RECT){10, 0, 20, 10}, &result));
    assert(!rect_intersect((RECT){0, 0, 10, 10}, (RECT){30, 30, 40, 40}, &result));
}

/**
 * @brief Dirty regions start empty and grow to the union of what is added.
 */
static void test_dirty(void)
{
    Dirty dirty;
    dirty_reset(&dirty);
    assert(dirty.empty);
    dirty_add(&dirty, (RECT){10, 10, 20, 20});
    assert(!dirty.empty);
    dirty_add(&dirty, (RECT){50, 5, 60, 15});
    assert(dirty.rect.left == 10 && dirty.rect.top == 5 && dirty.rect.right == 60 && dirty.rect.bottom == 20);
    dirty_add(&dirty, (RECT){0, 0, 0, 0});
    assert(dirty.rect.left == 10);
}

/**
 * @brief Inflate grows every side; the float conversion rounds outward and adds the margin.
 */
static void test_rect_conversions(void)
{
    RECT inflated = rect_inflate((RECT){10, 10, 20, 20}, 3);
    assert(inflated.left == 7 && inflated.top == 7 && inflated.right == 23 && inflated.bottom == 23);
    RECT enclosing = rect_from_float((FloatRect){1.2f, 2.7f, 9.1f, 9.9f}, 1.0f);
    assert(enclosing.left == 0 && enclosing.top == 1 && enclosing.right == 11 && enclosing.bottom == 11);
    FloatRect ordered = float_rect_from_points((Point){50, 40}, (Point){10, 90});
    assert(ordered.left == 10 && ordered.top == 40 && ordered.right == 50 && ordered.bottom == 90);
}

/**
 * @brief Segment distance covers the interior, both ends and a degenerate segment.
 */
static void test_segment_distance(void)
{
    Point a = {0, 0};
    Point b = {10, 0};
    assert(fabsf(segment_distance((Point){5, 3}, a, b) - 3.0f) < 1e-5f);
    assert(fabsf(segment_distance((Point){-3, 4}, a, b) - 5.0f) < 1e-5f);
    assert(fabsf(segment_distance((Point){13, 4}, a, b) - 5.0f) < 1e-5f);
    assert(fabsf(segment_distance((Point){3, 4}, a, a) - 5.0f) < 1e-5f);
}

/**
 * @brief The grow helper starts at the initial capacity, doubles when full and keeps the contents.
 */
static void test_grow(void)
{
    int *values = NULL;
    int capacity = 0;
    for (int i = 0; i < 100; i++) {
        int *grown = array_reserve_one(values, i, &capacity, sizeof(int), 4);
        assert(grown);
        values = grown;
        values[i] = i;
        assert(capacity >= i + 1);
    }
    assert(capacity == 128);
    for (int i = 0; i < 100; i++) {
        assert(values[i] == i);
    }
    free(values);
}

/**
 * @brief The parts of a dirty region cover every rectangle that was added, also after simplifying, and far
 * apart changes stay separate.
 */
static void test_dirty_parts(void)
{
    Dirty dirty;
    dirty_reset(&dirty);
    dirty_add(&dirty, (RECT){0, 0, 10, 10});
    dirty_add(&dirty, (RECT){1000, 1000, 1010, 1010});
    dirty_add(&dirty, (RECT){2, 2, 8, 8});
    dirty_simplify(&dirty);
    assert(dirty.partCount == 2);
    dirty_add(&dirty, (RECT){0, 0, 1010, 1000});
    dirty_simplify(&dirty);
    assert(dirty.partCount == 1 && dirty.parts[0].right == 1010 && dirty.parts[0].bottom == 1010);

    unsigned seed = 1;
    for (int round = 0; round < 500; round++) {
        RECT added[20];
        int count = 1 + round % 20;
        dirty_reset(&dirty);
        for (int i = 0; i < count; i++) {
            int values[4];
            for (int k = 0; k < 4; k++) {
                seed = seed * 1103515245u + 12345u;
                values[k] = (int)((seed >> 16) % 60);
            }
            added[i] =
                (RECT){values[0], values[1], values[0] + 1 + values[2] / 4, values[1] + 1 + values[3] / 4};
            dirty_add(&dirty, added[i]);
        }
        if (round % 2 == 0) {
            dirty_simplify(&dirty);
        }
        assert(dirty.partCount >= 1 && dirty.partCount <= DIRTY_PARTS);
        for (int i = 0; i < count; i++) {
            for (int y = added[i].top; y < added[i].bottom; y++) {
                for (int x = added[i].left; x < added[i].right; x++) {
                    bool covered = false;
                    for (int part = 0; part < dirty.partCount; part++) {
                        RECT area = dirty.parts[part];
                        covered |= x >= area.left && x < area.right && y >= area.top && y < area.bottom;
                    }
                    assert(covered);
                }
            }
        }
    }
}

int main(void)
{
    test_dirty_parts();
    test_intersect();
    test_dirty();
    test_rect_conversions();
    test_segment_distance();
    test_grow();
    printf("geometry tests passed\n");
    return 0;
}
