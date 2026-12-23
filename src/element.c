/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "element.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "grow.h"
#include "pen.h"
#include "text.h"

#define ELEMENT_BOUNDS_MARGIN 3.0f
#define PEN_MAX_RADIUS_FACTOR 12.0f
#define SELECTION_PADDING 3.5f
#define SHAPE_LABEL_MARGIN 4.0f

Element element_make(ElementType type, const Style *style)
{
    Element element;
    memset(&element, 0, sizeof element);
    element.type = type;
    element.style = *style;
    return element;
}

bool element_copy(Element *destination, const Element *source)
{
    *destination = *source;
    destination->points = NULL;
    destination->text = NULL;
    destination->pointCapacity = 0;
    if (source->pointCount > 0) {
        destination->points = malloc(sizeof(PenPoint) * (size_t)source->pointCount);
        if (!destination->points) {
            destination->pointCount = 0;
            return false;
        }
        memcpy(destination->points, source->points, sizeof(PenPoint) * (size_t)source->pointCount);
        destination->pointCapacity = source->pointCount;
    }
    if (source->text) {
        destination->text = _wcsdup(source->text);
        if (!destination->text) {
            free(destination->points);
            destination->points = NULL;
            destination->pointCount = 0;
            return false;
        }
    }
    return true;
}

void element_free(Element *element)
{
    free(element->points);
    free(element->text);
    memset(element, 0, sizeof *element);
}

/**
 * @brief Grows the remembered extent of a pen stroke by one point.
 * @param element Pen element.
 * @param point Point to include.
 * @param first true to start a new extent at this point.
 */
static void pen_extent_add(Element *element, const PenPoint *point, bool first)
{
    FloatRect *box = &element->penBox;
    if (first) {
        *box = (FloatRect){point->x, point->y, point->x, point->y};
        element->penPressure = point->pressure;
        return;
    }
    box->left = point->x < box->left ? point->x : box->left;
    box->right = point->x > box->right ? point->x : box->right;
    box->top = point->y < box->top ? point->y : box->top;
    box->bottom = point->y > box->bottom ? point->y : box->bottom;
    element->penPressure = point->pressure > element->penPressure ? point->pressure : element->penPressure;
}

bool element_add_point(Element *element, PenPoint point)
{
    PenPoint *grown = array_reserve_one(element->points, element->pointCount, &element->pointCapacity,
                                        sizeof(PenPoint), 64);
    if (!grown) {
        return false;
    }
    element->points = grown;
    element->points[element->pointCount++] = point;
    pen_extent_add(element, &point, element->pointCount == 1);
    return true;
}

bool element_set_text(Element *element, const wchar_t *text)
{
    wchar_t *copy = _wcsdup(text);
    if (!copy) {
        return false;
    }
    free(element->text);
    element->text = copy;
    return true;
}

FloatRect element_selection_box(const Element *element)
{
    FloatRect box = element_box(element);
    float pad = SELECTION_PADDING + element->style.width * 0.5f;
    box.left -= pad;
    box.top -= pad;
    box.right += pad;
    box.bottom += pad;
    return box;
}

RECT element_selection_bounds(const Element *element)
{
    return rect_from_float(element_selection_box(element), ELEMENT_HANDLE_SIZE);
}

FloatRect element_box(const Element *element)
{
    switch (element->type) {
    case ELEMENT_PEN:
        return element->pointCount == 0 ? (FloatRect){0, 0, 0, 0} : element->penBox;
    case ELEMENT_TEXT: {
        int width = 0;
        int height = 0;
        text_measure(text_font_for_face(element->style.face), element->text ? element->text : L"",
                     element->fontSize, &width, &height);
        return (FloatRect){element->from.x, element->from.y, element->from.x + (float)width,
                           element->from.y + (float)height};
    }
    default:
        return float_rect_from_points(element->from, element->to);
    }
}

/**
 * @brief Pixel bounds of the label of a shape, which may be larger than the shape.
 * @param element Rectangle, ellipse or diamond with text.
 * @return Rectangle with a margin for antialiasing.
 */
static RECT shape_label_bounds(const Element *element)
{
    int width = 0;
    int height = 0;
    text_measure(text_font_for_face(element->style.face), element->text, element->style.fontSize, &width,
                 &height);
    Point origin = element_shape_text_origin(element);
    return rect_from_float((FloatRect){origin.x, origin.y, origin.x + (float)width, origin.y + (float)height},
                           SHAPE_LABEL_MARGIN);
}

/**
 * @brief Smallest rectangle containing two rectangles.
 * @param a First rectangle.
 * @param b Second rectangle.
 * @return Union of both.
 */
static RECT rect_union(RECT a, RECT b)
{
    RECT out = a;
    out.left = b.left < a.left ? b.left : a.left;
    out.top = b.top < a.top ? b.top : a.top;
    out.right = b.right > a.right ? b.right : a.right;
    out.bottom = b.bottom > a.bottom ? b.bottom : a.bottom;
    return out;
}

RECT element_bounds(const Element *element)
{
    float margin = element->style.width + ELEMENT_BOUNDS_MARGIN;
    if (element->type == ELEMENT_LINE && element->style.arrowHeads != ARROW_HEAD_NONE) {
        margin += ARROWHEAD_SIZE;
    } else if (element->type == ELEMENT_PEN) {
        margin = element->style.width * PEN_MAX_RADIUS_FACTOR + ELEMENT_BOUNDS_MARGIN;
    } else if (element->type == ELEMENT_TEXT) {
        margin = 4.0f;
    }
    RECT bounds = rect_from_float(element_box(element), margin);
    if (element_is_shape(element) && element->text && element->text[0]) {
        bounds = rect_union(bounds, shape_label_bounds(element));
    }
    return bounds;
}

RECT element_ink_bounds(const Element *element)
{
    if (element->type != ELEMENT_PEN) {
        return element_bounds(element);
    }
    return rect_from_float(element_box(element), pen_reach(element));
}

void element_translate(Element *element, float dx, float dy)
{
    element->from.x += dx;
    element->from.y += dy;
    element->to.x += dx;
    element->to.y += dy;
    for (int i = 0; i < element->pointCount; i++) {
        element->points[i].x += dx;
        element->points[i].y += dy;
        pen_extent_add(element, &element->points[i], i == 0);
    }
}

/**
 * @brief Maps one coordinate between boxes along one axis.
 * @param value Coordinate to map.
 * @param oldMin Old box minimum.
 * @param oldMax Old box maximum.
 * @param newMin New box minimum.
 * @param newMax New box maximum.
 * @return Mapped coordinate; collapses to newMin when the old extent is zero.
 */
static float remap_axis(float value, float oldMin, float oldMax, float newMin, float newMax)
{
    float extent = oldMax - oldMin;
    if (fabsf(extent) < 1e-4f) {
        return newMin;
    }
    return newMin + (value - oldMin) / extent * (newMax - newMin);
}

void element_remap(Element *element, FloatRect oldBox, FloatRect newBox)
{
    element->from.x = remap_axis(element->from.x, oldBox.left, oldBox.right, newBox.left, newBox.right);
    element->from.y = remap_axis(element->from.y, oldBox.top, oldBox.bottom, newBox.top, newBox.bottom);
    element->to.x = remap_axis(element->to.x, oldBox.left, oldBox.right, newBox.left, newBox.right);
    element->to.y = remap_axis(element->to.y, oldBox.top, oldBox.bottom, newBox.top, newBox.bottom);
    for (int i = 0; i < element->pointCount; i++) {
        element->points[i].x =
            remap_axis(element->points[i].x, oldBox.left, oldBox.right, newBox.left, newBox.right);
        element->points[i].y =
            remap_axis(element->points[i].y, oldBox.top, oldBox.bottom, newBox.top, newBox.bottom);
        pen_extent_add(element, &element->points[i], i == 0);
    }
}

bool element_is_shape(const Element *element)
{
    return element->type == ELEMENT_RECTANGLE || element->type == ELEMENT_ELLIPSE ||
           element->type == ELEMENT_DIAMOND;
}

bool element_is_filled(const Element *element)
{
    return element_is_shape(element) && (element->style.fill >> 24) != 0;
}

Point element_shape_text_origin(const Element *element)
{
    int width = 0;
    int height = 0;
    text_measure(text_font_for_face(element->style.face), element->text ? element->text : L"",
                 element->style.fontSize, &width, &height);
    FloatRect box = element_box(element);
    return (Point){(box.left + box.right - (float)width) * 0.5f,
                   (box.top + box.bottom - (float)height) * 0.5f};
}
