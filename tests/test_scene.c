/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../src/hittest.h"
#include "../src/pen.h"
#include "../src/scene.h"

/**
 * @brief Builds a rectangle element for tests.
 * @param left Left edge.
 * @param top Top edge.
 * @param right Right edge.
 * @param bottom Bottom edge.
 * @return Rectangle element with the default style.
 */
static Element make_rectangle(float left, float top, float right, float bottom)
{
    Style style = style_default();
    Element element = element_make(ELEMENT_RECTANGLE, &style);
    element.from = (Point){left, top};
    element.to = (Point){right, bottom};
    return element;
}

/**
 * @brief Add, undo and redo restore the element list exactly.
 */
static void test_add_undo_redo(void)
{
    Scene scene;
    scene_init(&scene);
    Element first = make_rectangle(0, 0, 10, 10);
    Element second = make_rectangle(20, 20, 40, 40);
    assert(scene_add(&scene, &first));
    scene_commit(&scene);
    assert(scene_add(&scene, &second));
    scene_commit(&scene);
    assert(scene.count == 2);
    assert(scene_undo(&scene));
    assert(scene.count == 1);
    assert(scene_undo(&scene));
    assert(scene.count == 0);
    assert(!scene_undo(&scene));
    assert(scene_redo(&scene));
    assert(scene_redo(&scene));
    assert(scene.count == 2);
    assert(!scene_redo(&scene));
    scene_destroy(&scene);
}

/**
 * @brief A new commit discards the redo stack.
 */
static void test_commit_clears_redo(void)
{
    Scene scene;
    scene_init(&scene);
    Element first = make_rectangle(0, 0, 10, 10);
    assert(scene_add(&scene, &first));
    scene_commit(&scene);
    assert(scene_undo(&scene));
    assert(scene_can_redo(&scene));
    Element second = make_rectangle(5, 5, 15, 15);
    assert(scene_add(&scene, &second));
    scene_commit(&scene);
    assert(!scene_can_redo(&scene));
    scene_destroy(&scene);
}

/**
 * @brief Clear is one undoable step that restores order.
 */
static void test_clear_is_undoable(void)
{
    Scene scene;
    scene_init(&scene);
    for (int i = 0; i < 3; i++) {
        Element element = make_rectangle((float)i * 30, 0, (float)i * 30 + 20, 20);
        assert(scene_add(&scene, &element));
        scene_commit(&scene);
    }
    scene_clear(&scene);
    assert(scene.count == 0);
    assert(scene_undo(&scene));
    assert(scene.count == 3);
    assert(scene.items[0].from.x == 0 && scene.items[1].from.x == 30 && scene.items[2].from.x == 60);
    assert(scene_redo(&scene));
    assert(scene.count == 0);
    scene_destroy(&scene);
}

/**
 * @brief A recorded in-place change undoes to the old geometry and redoes to the new.
 */
static void test_record_change(void)
{
    Scene scene;
    scene_init(&scene);
    Element element = make_rectangle(0, 0, 10, 10);
    assert(scene_add(&scene, &element));
    scene_commit(&scene);
    Element before;
    assert(element_copy(&before, &scene.items[0]));
    element_translate(&scene.items[0], 100, 50);
    scene_record_change(&scene, 0, &before);
    scene_commit(&scene);
    assert(scene.items[0].from.x == 100);
    assert(scene_undo(&scene));
    assert(scene.items[0].from.x == 0);
    assert(scene_redo(&scene));
    assert(scene.items[0].from.x == 100 && scene.items[0].from.y == 50);
    scene_destroy(&scene);
}

/**
 * @brief Shifting the scene moves the elements and both histories, and is not an undo step itself.
 */
static void test_translate_shifts_history(void)
{
    Scene scene;
    scene_init(&scene);
    Element first = make_rectangle(0, 0, 10, 10);
    Element second = make_rectangle(20, 20, 40, 40);
    assert(scene_add(&scene, &first));
    scene_commit(&scene);
    assert(scene_add(&scene, &second));
    scene_commit(&scene);
    assert(scene_undo(&scene));
    scene_translate(&scene, -100, 50);
    assert(scene.items[0].from.x == -100 && scene.items[0].to.y == 60);
    assert(scene_redo(&scene));
    assert(scene.count == 2 && scene.items[1].from.x == -80 && scene.items[1].from.y == 70);
    scene_clear(&scene);
    scene_translate(&scene, 100, -50);
    assert(scene_undo(&scene));
    assert(scene.count == 2 && scene.items[0].from.x == 0 && scene.items[1].from.y == 20);
    assert(scene_undo(&scene) && scene_undo(&scene) && !scene_undo(&scene));
    scene_destroy(&scene);
}

/**
 * @brief Removing several elements in one step undoes together.
 */
static void test_grouped_remove(void)
{
    Scene scene;
    scene_init(&scene);
    for (int i = 0; i < 4; i++) {
        Element element = make_rectangle((float)i * 30, 0, (float)i * 30 + 20, 20);
        assert(scene_add(&scene, &element));
        scene_commit(&scene);
    }
    scene_remove(&scene, 2);
    scene_remove(&scene, 0);
    scene_commit(&scene);
    assert(scene.count == 2);
    assert(scene_undo(&scene));
    assert(scene.count == 4);
    assert(scene.items[0].from.x == 0 && scene.items[2].from.x == 60);
    scene_destroy(&scene);
}

/**
 * @brief Pen strokes stay editable and survive copying.
 */
static void test_pen_copy(void)
{
    Style style = style_default();
    Element stroke = element_make(ELEMENT_PEN, &style);
    PenBuilder builder;
    assert(pen_begin(&builder, &stroke, (Point){10, 10}, -1.0f));
    for (int i = 1; i < 40; i++) {
        pen_add(&builder, &stroke, (Point){10.0f + (float)i * 3.0f, 10.0f + (float)(i % 5)}, -1.0f);
    }
    assert(stroke.pointCount > 10);
    Element copy;
    assert(element_copy(&copy, &stroke));
    assert(copy.pointCount == stroke.pointCount);
    assert(copy.points != stroke.points);
    assert(hit_element(&copy, (Point){40, 12}, 4.0f));
    assert(!hit_element(&copy, (Point){40, 200}, 4.0f));
    element_free(&copy);
    element_free(&stroke);
}

/**
 * @brief Hit testing: unfilled rectangles hit only on the border, filled ones inside too.
 */
static void test_hit_rectangle(void)
{
    Element rectangle = make_rectangle(100, 100, 200, 200);
    assert(hit_element(&rectangle, (Point){100, 150}, 4.0f));
    assert(!hit_element(&rectangle, (Point){150, 150}, 4.0f));
    rectangle.style.fill = COLOR_FILL_BLUE;
    assert(hit_element(&rectangle, (Point){150, 150}, 4.0f));
    assert(!hit_element(&rectangle, (Point){300, 300}, 4.0f));
}

/**
 * @brief Remapping scales geometry between boxes.
 */
static void test_remap(void)
{
    Element rectangle = make_rectangle(0, 0, 100, 100);
    FloatRect oldBox = {0, 0, 100, 100};
    FloatRect newBox = {0, 0, 200, 50};
    element_remap(&rectangle, oldBox, newBox);
    assert(rectangle.to.x == 200 && rectangle.to.y == 50);
}

/** @brief Number of reallocations still allowed to succeed, or -1 for no limit. */
static int g_reallocBudget = -1;

/**
 * @brief Linker-wrapped realloc that fails once the test's budget is spent.
 * @param block Block to resize.
 * @param size New size in bytes.
 * @return The resized block, or NULL when the budget is exhausted.
 */
void *__wrap_realloc(void *block, size_t size);

/** @brief The real realloc, supplied by the linker through --wrap. */
void *__real_realloc(void *block, size_t size);

void *__wrap_realloc(void *block, size_t size)
{
    if (g_reallocBudget == 0) {
        return NULL;
    }
    if (g_reallocBudget > 0) {
        g_reallocBudget--;
    }
    return __real_realloc(block, size);
}

/**
 * @brief Builds a pen stroke with a few points so that copying it allocates.
 * @return Stroke element owning its point buffer.
 */
static Element make_stroke(void)
{
    Style style = style_default();
    Element stroke = element_make(ELEMENT_PEN, &style);
    for (int i = 0; i < 5; i++) {
        assert(element_add_point(&stroke, (PenPoint){(float)i * 10.0f, 5.0f, 0.5f}));
    }
    return stroke;
}

/** @brief scene_add that cannot grow the step list leaves the scene, the pending step and the element
 * untouched. */
static void test_add_fails_when_step_cannot_grow(void)
{
    Scene scene;
    scene_init(&scene);
    Element stroke = make_stroke();
    g_reallocBudget = 0;
    assert(!scene_add(&scene, &stroke));
    g_reallocBudget = -1;
    assert(scene.count == 0);
    assert(scene.pending.count == 0);
    assert(stroke.points != NULL && stroke.pointCount == 5);
    element_free(&stroke);
    scene_destroy(&scene);
}

/** @brief scene_add that cannot grow the item list rolls back the recorded operation and leaves no dangling
 * element. */
static void test_add_fails_when_items_cannot_grow(void)
{
    Scene scene;
    scene_init(&scene);
    Element stroke = make_stroke();
    g_reallocBudget = 1;
    assert(!scene_add(&scene, &stroke));
    g_reallocBudget = -1;
    assert(scene.count == 0);
    assert(scene.pending.count == 0);
    assert(stroke.points != NULL && stroke.pointCount == 5);
    scene_commit(&scene);
    assert(!scene_can_undo(&scene));
    assert(scene_add(&scene, &stroke));
    assert(stroke.points == NULL);
    scene_commit(&scene);
    assert(scene.count == 1 && scene_can_undo(&scene));
    assert(scene_undo(&scene));
    assert(scene.count == 0);
    assert(scene_redo(&scene));
    assert(scene.count == 1 && scene.items[0].pointCount == 5);
    scene_destroy(&scene);
}

/** @brief A remove that cannot be recorded drops the whole history instead of leaving a stale one. */
static void test_remove_without_record_discards_history(void)
{
    Scene scene;
    scene_init(&scene);
    Element stroke = make_stroke();
    assert(scene_add(&scene, &stroke));
    scene_commit(&scene);
    assert(scene_can_undo(&scene));
    g_reallocBudget = 0;
    scene_remove(&scene, 0);
    g_reallocBudget = -1;
    assert(scene.count == 0);
    assert(!scene_can_undo(&scene) && !scene_can_redo(&scene));
    scene_destroy(&scene);
}

/** @brief A commit that cannot be stored drops the history instead of keeping unrelated older steps. */
static void test_commit_failure_discards_history(void)
{
    Scene scene;
    scene_init(&scene);
    Element first = make_stroke();
    assert(scene_add(&scene, &first));
    Element second = make_stroke();
    assert(scene_add(&scene, &second));
    g_reallocBudget = 0;
    scene_commit(&scene);
    g_reallocBudget = -1;
    assert(scene.count == 2);
    assert(scene.pending.count == 0);
    assert(!scene_can_undo(&scene) && !scene_can_redo(&scene));
    scene_destroy(&scene);
}

/** @brief An undo whose redo record cannot be stored still changes the scene and leaves no stale history. */
static void test_undo_without_redo_record_discards_history(void)
{
    Scene scene;
    scene_init(&scene);
    Element stroke = make_stroke();
    assert(scene_add(&scene, &stroke));
    scene_commit(&scene);
    g_reallocBudget = 0;
    assert(scene_undo(&scene));
    g_reallocBudget = -1;
    assert(scene.count == 0);
    assert(!scene_can_undo(&scene) && !scene_can_redo(&scene));
    scene_destroy(&scene);
}

int main(void)
{
    test_remove_without_record_discards_history();
    test_commit_failure_discards_history();
    test_undo_without_redo_record_discards_history();
    test_add_fails_when_step_cannot_grow();
    test_add_fails_when_items_cannot_grow();
    test_add_undo_redo();
    test_commit_clears_redo();
    test_clear_is_undoable();
    test_record_change();
    test_translate_shifts_history();
    test_grouped_remove();
    test_pen_copy();
    test_hit_rectangle();
    test_remap();
    puts("scene tests passed");
    return 0;
}
