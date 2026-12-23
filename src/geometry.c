/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "geometry.h"

#include <math.h>

#define DIRTY_WORTH_FACTOR 3
#define DIRTY_WORTH_DIVISOR 4

void dirty_reset(Dirty *dirty)
{
    dirty->empty = true;
    dirty->partCount = 0;
    dirty->rect = (RECT){0, 0, 0, 0};
}

/**
 * @brief Returns the smallest rectangle around two others.
 */
static RECT rect_union(RECT a, RECT b)
{
    a.left = a.left < b.left ? a.left : b.left;
    a.top = a.top < b.top ? a.top : b.top;
    a.right = a.right > b.right ? a.right : b.right;
    a.bottom = a.bottom > b.bottom ? a.bottom : b.bottom;
    return a;
}

/**
 * @brief Returns the number of pixels in a rectangle.
 */
static long long rect_area(RECT rect)
{
    return (long long)(rect.right - rect.left) * (rect.bottom - rect.top);
}

/**
 * @brief Adds a rectangle to the parts, merging it with others while that repaints no more pixels, and with
 * the cheapest one when all parts are taken.
 * @param dirty Region to grow.
 * @param rect Rectangle that is not empty.
 */
static void add_part(Dirty *dirty, RECT rect)
{
    for (;;) {
        int best = -1;
        long long bestGrowth = 0;
        for (int i = 0; i < dirty->partCount; i++) {
            RECT merged = rect_union(dirty->parts[i], rect);
            long long growth = rect_area(merged) - rect_area(dirty->parts[i]) - rect_area(rect);
            if (best < 0 || growth < bestGrowth) {
                best = i;
                bestGrowth = growth;
            }
        }
        if (best < 0 || (bestGrowth > 0 && dirty->partCount < DIRTY_PARTS)) {
            dirty->parts[dirty->partCount++] = rect;
            return;
        }
        rect = rect_union(dirty->parts[best], rect);
        dirty->parts[best] = dirty->parts[--dirty->partCount];
    }
}

void dirty_add(Dirty *dirty, RECT rect)
{
    if (rect.right <= rect.left || rect.bottom <= rect.top) {
        return;
    }
    dirty->rect = dirty->empty ? rect : rect_union(dirty->rect, rect);
    dirty->empty = false;
    add_part(dirty, rect);
}

void dirty_simplify(Dirty *dirty)
{
    long long area = 0;
    for (int i = 0; i < dirty->partCount; i++) {
        area += rect_area(dirty->parts[i]);
    }
    if (dirty->partCount > 1 && area * DIRTY_WORTH_DIVISOR > rect_area(dirty->rect) * DIRTY_WORTH_FACTOR) {
        dirty->parts[0] = dirty->rect;
        dirty->partCount = 1;
    }
}

bool rect_intersect(RECT a, RECT b, RECT *result)
{
    RECT out;
    out.left = a.left > b.left ? a.left : b.left;
    out.top = a.top > b.top ? a.top : b.top;
    out.right = a.right < b.right ? a.right : b.right;
    out.bottom = a.bottom < b.bottom ? a.bottom : b.bottom;
    if (out.right <= out.left || out.bottom <= out.top) {
        return false;
    }
    *result = out;
    return true;
}

RECT rect_inflate(RECT rect, int amount)
{
    rect.left -= amount;
    rect.top -= amount;
    rect.right += amount;
    rect.bottom += amount;
    return rect;
}

RECT rect_from_float(FloatRect box, float margin)
{
    RECT rect;
    rect.left = (LONG)floorf(box.left - margin);
    rect.top = (LONG)floorf(box.top - margin);
    rect.right = (LONG)ceilf(box.right + margin);
    rect.bottom = (LONG)ceilf(box.bottom + margin);
    return rect;
}

FloatRect float_rect_from_points(Point a, Point b)
{
    FloatRect box;
    box.left = a.x < b.x ? a.x : b.x;
    box.right = a.x > b.x ? a.x : b.x;
    box.top = a.y < b.y ? a.y : b.y;
    box.bottom = a.y > b.y ? a.y : b.y;
    return box;
}

float segment_distance(Point point, Point from, Point to)
{
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float lengthSquared = dx * dx + dy * dy;
    float t = 0.0f;
    if (lengthSquared > 0.0f) {
        t = ((point.x - from.x) * dx + (point.y - from.y) * dy) / lengthSquared;
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    }
    float px = from.x + dx * t - point.x;
    float py = from.y + dy * t - point.y;
    return sqrtf(px * px + py * py);
}
