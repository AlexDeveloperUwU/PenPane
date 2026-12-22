/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "picker.h"

#include <dwmapi.h>
#include <stdlib.h>
#include <wchar.h>
#include <windowsx.h>

#include "canvas.h"
#include "icons.h"
#include "picker_layout.h"
#include "shapes_ui.h"
#include "text.h"
#include "theme.h"
#include "ui_internal.h"

#define PICKER_CLASS L"PenPanePicker"
#define PICTURE_HEIGHT 200
#define PICTURE_HEIGHT_MIN 96
#define ICON_TILE_RATIO 130
#define TILE_PADDING 8
#define TILE_GAP 12
#define CAPTION_HEIGHT 36
#define HEADER_HEIGHT 32
#define HEADER_FONT 15
#define CAPTION_FONT 13
#define SMALL_ICON 18
#define LARGE_ICON 48
#define WIDTH_SHARE_PERCENT 65
#define HEIGHT_SHARE_PERCENT 85
#define ICON_TIMEOUT_MS 50
#define CORNER_PREFERENCE_ATTRIBUTE 33
#define CORNER_ROUND 2

_Static_assert(PICKER_TILE_MAX > ATTACH_LIST_MAX, "every listed window and the whole screen need a tile");

/** @brief Compositor functions, loaded while the picker is open; any may be NULL. */
typedef struct Compositor {
    HMODULE library;
    HRESULT(WINAPI *registerThumbnail)(HWND, HWND, PHTHUMBNAIL);
    HRESULT(WINAPI *unregisterThumbnail)(HTHUMBNAIL);
    HRESULT(WINAPI *updateThumbnail)(HTHUMBNAIL, const DWM_THUMBNAIL_PROPERTIES *);
    HRESULT(WINAPI *sourceSize)(HTHUMBNAIL, PSIZE);
    HRESULT(WINAPI *setAttribute)(HWND, DWORD, LPCVOID, DWORD);
} Compositor;

/** @brief One choice. window is NULL for the whole screen; thumbnail is NULL without a live picture. */
typedef struct Tile {
    HWND window;
    HICON icon;
    HTHUMBNAIL thumbnail;
    wchar_t title[ATTACH_TITLE_CHARS];
} Tile;

/** @brief Picker instance. */
struct Picker {
    HWND window;
    HWND owner;
    UINT message;
    HWND attached;
    bool finished;
    float scale;
    PickerGrid grid;
    int scroll;
    int selected;
    POINT cursor;
    Canvas canvas;
    Compositor compositor;
    Tile tiles[PICKER_TILE_MAX];
};

/**
 * @brief Loads the compositor functions; missing ones leave the picker without live pictures.
 * @param compositor Receives the functions.
 */
static void compositor_load(Compositor *compositor)
{
    HMODULE library = LoadLibraryW(L"dwmapi.dll");
    compositor->library = library;
    if (!library) {
        return;
    }
    typedef void (*Function)(void);
    compositor->registerThumbnail =
        (HRESULT(WINAPI *)(HWND, HWND, PHTHUMBNAIL))(Function)GetProcAddress(library, "DwmRegisterThumbnail");
    compositor->unregisterThumbnail =
        (HRESULT(WINAPI *)(HTHUMBNAIL))(Function)GetProcAddress(library, "DwmUnregisterThumbnail");
    compositor->updateThumbnail = (HRESULT(WINAPI *)(HTHUMBNAIL, const DWM_THUMBNAIL_PROPERTIES *))(
        Function)GetProcAddress(library, "DwmUpdateThumbnailProperties");
    compositor->sourceSize = (HRESULT(WINAPI *)(HTHUMBNAIL, PSIZE))(Function)GetProcAddress(
        library, "DwmQueryThumbnailSourceSize");
    compositor->setAttribute = (HRESULT(WINAPI *)(HWND, DWORD, LPCVOID, DWORD))(Function)GetProcAddress(
        library, "DwmSetWindowAttribute");
}

/**
 * @brief Reads the icon of a window without waiting for a program that does not respond.
 * @param window Window to query.
 * @return Icon owned by the other program, or NULL.
 */
static HICON window_icon(HWND window)
{
    static const WPARAM KINDS[] = {ICON_BIG, ICON_SMALL2};
    for (size_t i = 0; i < ARRAYSIZE(KINDS); i++) {
        DWORD_PTR icon = 0;
        if (SendMessageTimeoutW(window, WM_GETICON, KINDS[i], 0, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                                ICON_TIMEOUT_MS, &icon) &&
            icon) {
            return (HICON)icon;
        }
    }
    HICON icon = (HICON)GetClassLongPtrW(window, GCLP_HICON);
    return icon ? icon : (HICON)GetClassLongPtrW(window, GCLP_HICONSM);
}

/**
 * @brief Area of a tile that holds the picture.
 * @param picker Instance.
 * @param tile Tile rectangle.
 * @return Rectangle below the caption.
 */
static RECT picture_area(const Picker *picker, const RECT *tile)
{
    int pad = ui_px(picker->scale, TILE_PADDING);
    return (RECT){tile->left + pad, tile->top + ui_px(picker->scale, CAPTION_HEIGHT), tile->right - pad,
                  tile->bottom - pad};
}

/**
 * @brief Places every live picture in its tile, keeping its proportions, and hides the ones out of view.
 * @param picker Instance.
 */
static void place_thumbnails(Picker *picker)
{
    for (int i = 0; i < picker->grid.count; i++) {
        HTHUMBNAIL thumbnail = picker->tiles[i].thumbnail;
        SIZE source = {0, 0};
        if (!thumbnail) {
            continue;
        }
        DWM_THUMBNAIL_PROPERTIES properties = {.dwFlags = DWM_TNP_VISIBLE, .fVisible = FALSE};
        RECT tile;
        if (picker_tile(&picker->grid, picker->scroll, i, &tile) &&
            SUCCEEDED(picker->compositor.sourceSize(thumbnail, &source)) && source.cx > 0 && source.cy > 0) {
            RECT area = picture_area(picker, &tile);
            int width = area.right - area.left;
            int height = MulDiv(width, source.cy, source.cx);
            if (height > area.bottom - area.top) {
                height = area.bottom - area.top;
                width = MulDiv(height, source.cx, source.cy);
            }
            int x = area.left + (area.right - area.left - width) / 2;
            int y = area.top + (area.bottom - area.top - height) / 2;
            properties.dwFlags |= DWM_TNP_RECTDESTINATION;
            properties.rcDestination = (RECT){x, y, x + width, y + height};
            properties.fVisible = TRUE;
        }
        picker->compositor.updateThumbnail(thumbnail, &properties);
    }
}

/**
 * @brief Draws one line of text, cutting it with "..." when it is wider than its box.
 * @param canvas Target canvas.
 * @param text Text to draw.
 * @param size Font height in pixels.
 * @param box Box; the text is left-aligned and centered vertically.
 * @param color Text color.
 */
static void draw_text(Canvas *canvas, const wchar_t *text, int size, const RECT *box, Color color)
{
    wchar_t shown[ATTACH_TITLE_CHARS + 4];
    int width = 0;
    int height = 0;
    lstrcpynW(shown, text, ATTACH_TITLE_CHARS);
    int length = (int)wcslen(shown);
    text_measure(TEXT_FONT_UI, shown, size, &width, &height);
    while (width > box->right - box->left && length > 0) {
        length--;
        wmemcpy(shown + length, L"...", 4);
        text_measure(TEXT_FONT_UI, shown, size, &width, &height);
    }
    Mask mask;
    if (text_make_mask(&mask, TEXT_FONT_UI, shown, size, box->left,
                       box->top + (box->bottom - box->top - height) / 2)) {
        mask_blend(canvas, &mask, color);
        mask_destroy(&mask);
    }
}

/**
 * @brief Draws the program icon of a tile, or a stand-in when it has none.
 * @param picker Instance.
 * @param tile Tile to draw.
 * @param centerX Icon center x.
 * @param centerY Icon center y.
 * @param size Icon size in pixels.
 */
static void draw_tile_icon(Picker *picker, const Tile *tile, int centerX, int centerY, int size)
{
    if (tile->icon && DrawIconEx(picker->canvas.dc, centerX - size / 2, centerY - size / 2, tile->icon, size,
                                 size, 0, NULL, DI_NORMAL)) {
        GdiFlush();
        return;
    }
    icon_draw(&picker->canvas, tile->window ? ICON_WINDOW : ICON_MODE_DESKTOP, (float)centerX, (float)centerY,
              (float)size, COLOR_ICON);
}

/**
 * @brief Draws one tile.
 * @param picker Instance.
 * @param index Tile index.
 * @param rect Tile rectangle.
 */
static void draw_tile(Picker *picker, int index, const RECT *rect)
{
    const Tile *tile = &picker->tiles[index];
    float scale = picker->scale;
    float width = (float)(rect->right - rect->left);
    float height = (float)(rect->bottom - rect->top);
    ui_fill_round_rect(&picker->canvas, (float)rect->left, (float)rect->top, width, height,
                       ISLAND_RADIUS * scale,
                       index == picker->selected ? COLOR_ISLAND_SELECTED : COLOR_ISLAND_HOVER);
    if (index == picker->selected) {
        ui_stroke_round_rect(&picker->canvas, (float)rect->left + scale, (float)rect->top + scale,
                             width - 2 * scale, height - 2 * scale, ISLAND_RADIUS * scale, 2 * scale,
                             COLOR_PRIMARY);
    }
    RECT picture = picture_area(picker, rect);
    if (!tile->thumbnail) {
        draw_tile_icon(picker, tile, (picture.left + picture.right) / 2, (picture.top + picture.bottom) / 2,
                       ui_px(scale, LARGE_ICON));
    }
    int icon = ui_px(scale, SMALL_ICON);
    int middle = (rect->top + picture.top) / 2;
    RECT caption = {picture.left, rect->top, picture.right, picture.top};
    if (tile->thumbnail) {
        draw_tile_icon(picker, tile, caption.left + icon / 2, middle, icon);
        caption.left += icon + ui_px(scale, TILE_PADDING);
    }
    if (tile->window && tile->window == picker->attached) {
        icon_draw(&picker->canvas, ICON_PIN, (float)caption.right - (float)icon / 2.0F, (float)middle,
                  (float)icon, COLOR_PRIMARY);
        caption.right -= icon + ui_px(scale, TILE_PADDING);
    }
    draw_text(&picker->canvas, tile->title, ui_px(scale, CAPTION_FONT), &caption,
              index == picker->selected ? COLOR_ICON_SELECTED : COLOR_ICON);
}

/**
 * @brief Draws everything but the live pictures.
 * @param picker Instance.
 */
static void draw_picker(Picker *picker)
{
    RECT all = canvas_area(&picker->canvas);
    canvas_fill(&picker->canvas, &all, COLOR_ISLAND);
    int margin = picker->grid.gap + ui_px(picker->scale, TILE_PADDING);
    RECT header = {margin, picker->grid.gap, all.right - margin, picker->grid.header + picker->grid.gap};
    draw_text(&picker->canvas,
              picker->grid.visibleRows < picker->grid.rows ? L"Choose a window to draw on (scroll for more)"
                                                           : L"Choose a window to draw on",
              ui_px(picker->scale, HEADER_FONT), &header, COLOR_ICON);
    for (int i = 0; i < picker->grid.count; i++) {
        RECT tile;
        if (picker_tile(&picker->grid, picker->scroll, i, &tile)) {
            draw_tile(picker, i, &tile);
        }
    }
}

/**
 * @brief Sends the result once; later calls do nothing.
 * @param picker Instance.
 * @param choice Kind of result.
 * @param window Chosen window, or NULL.
 */
static void finish(Picker *picker, PickerChoice choice, HWND window)
{
    if (!picker->finished) {
        picker->finished = PostMessageW(picker->owner, picker->message, (WPARAM)choice, (LPARAM)window) != 0;
    }
}

/**
 * @brief Ends with a tile as the choice.
 * @param picker Instance.
 * @param index Tile index.
 */
static void choose(Picker *picker, int index)
{
    HWND window = picker->tiles[index].window;
    finish(picker, window ? PICKER_WINDOW : PICKER_WHOLE_SCREEN, window);
}

/**
 * @brief Changes the selection and the rows in view, repainting only when something changed.
 * @param picker Instance.
 * @param selected New selected tile.
 * @param scroll New first row in view.
 */
static void show_state(Picker *picker, int selected, int scroll)
{
    if (scroll != picker->scroll) {
        picker->scroll = scroll;
        place_thumbnails(picker);
    } else if (selected == picker->selected) {
        return;
    }
    picker->selected = selected;
    InvalidateRect(picker->window, NULL, FALSE);
}

/**
 * @brief Selects a tile and scrolls to it.
 * @param picker Instance.
 * @param index Tile index.
 */
static void select_tile(Picker *picker, int index)
{
    show_state(picker, index, picker_reveal(&picker->grid, picker->scroll, index));
}

/**
 * @brief Handles a key press.
 * @param picker Instance.
 * @param key Virtual key code.
 */
static void handle_key(Picker *picker, WPARAM key)
{
    int count = picker->grid.count;
    switch (key) {
    case VK_LEFT:
        select_tile(picker, picker_move(&picker->grid, picker->selected, -1, 0));
        break;
    case VK_RIGHT:
        select_tile(picker, picker_move(&picker->grid, picker->selected, 1, 0));
        break;
    case VK_UP:
        select_tile(picker, picker_move(&picker->grid, picker->selected, 0, -1));
        break;
    case VK_DOWN:
        select_tile(picker, picker_move(&picker->grid, picker->selected, 0, 1));
        break;
    case VK_TAB:
        select_tile(picker, (picker->selected + (GetKeyState(VK_SHIFT) < 0 ? count - 1 : 1)) % count);
        break;
    case VK_HOME:
        select_tile(picker, 0);
        break;
    case VK_END:
        select_tile(picker, count - 1);
        break;
    case VK_RETURN:
    case VK_SPACE:
        choose(picker, picker->selected);
        break;
    case VK_ESCAPE:
        finish(picker, PICKER_CANCELLED, NULL);
        break;
    default:
        break;
    }
}

/**
 * @brief Selects the tile under the pointer, ignoring the moves Windows reports when nothing moved.
 * @param picker Instance.
 * @param x Client x.
 * @param y Client y.
 */
static void handle_hover(Picker *picker, int x, int y)
{
    POINT cursor = {x, y};
    ClientToScreen(picker->window, &cursor);
    if (cursor.x == picker->cursor.x && cursor.y == picker->cursor.y) {
        return;
    }
    picker->cursor = cursor;
    int index = picker_hit(&picker->grid, picker->scroll, x, y);
    if (index >= 0) {
        show_state(picker, index, picker->scroll);
    }
}

/**
 * @brief Copies the drawn picker to the screen.
 * @param picker Instance.
 */
static void paint(Picker *picker)
{
    PAINTSTRUCT paint;
    HDC target = BeginPaint(picker->window, &paint);
    draw_picker(picker);
    GdiFlush();
    BitBlt(target, 0, 0, picker->canvas.width, picker->canvas.height, picker->canvas.dc, 0, 0, SRCCOPY);
    EndPaint(picker->window, &paint);
}

/**
 * @brief Window procedure of the picker.
 * @param window Window handle.
 * @param message Window message.
 * @param wparam First parameter.
 * @param lparam Second parameter.
 * @return Message result.
 */
static LRESULT CALLBACK picker_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Picker *picker = (Picker *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (!picker) {
        return DefWindowProcW(window, message, wparam, lparam);
    }
    switch (message) {
    case WM_PAINT:
        paint(picker);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_ACTIVATE:
        if (LOWORD(wparam) == WA_INACTIVE) {
            finish(picker, PICKER_CANCELLED, NULL);
        }
        return 0;
    case WM_CLOSE:
        finish(picker, PICKER_CANCELLED, NULL);
        return 0;
    case WM_KEYDOWN:
        handle_key(picker, wparam);
        return 0;
    case WM_MOUSEMOVE:
        handle_hover(picker, GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        return 0;
    case WM_MOUSEWHEEL:
        show_state(picker, picker->selected,
                   picker_clamp_scroll(&picker->grid,
                                       picker->scroll + (GET_WHEEL_DELTA_WPARAM(wparam) > 0 ? -1 : 1)));
        return 0;
    case WM_LBUTTONUP: {
        int index = picker_hit(&picker->grid, picker->scroll, GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        if (index >= 0) {
            choose(picker, index);
        }
        return 0;
    }
    default:
        return DefWindowProcW(window, message, wparam, lparam);
    }
}

/**
 * @brief Fills the tiles from the setup and selects the first one to offer.
 * @param picker Instance.
 * @param setup What to offer.
 * @return Number of tiles.
 */
static int fill_tiles(Picker *picker, const PickerSetup *setup)
{
    int count = 0;
    if (setup->attached) {
        lstrcpynW(picker->tiles[count++].title, L"Whole screen", ATTACH_TITLE_CHARS);
    }
    picker->selected = setup->windows->count > 0 ? count : 0;
    for (int i = 0; i < setup->windows->count; i++) {
        const AttachChoice *choice = &setup->windows->items[i];
        Tile *tile = &picker->tiles[count];
        tile->window = choice->window;
        tile->icon = window_icon(choice->window);
        lstrcpynW(tile->title, choice->title, ATTACH_TITLE_CHARS);
        if (choice->window == setup->selected) {
            picker->selected = count;
        }
        count++;
    }
    return count;
}

/**
 * @brief Connects a live picture to every window that is not minimized.
 * @param picker Instance.
 * @param count Number of tiles.
 */
static void register_thumbnails(Picker *picker, int count)
{
    const Compositor *compositor = &picker->compositor;
    if (!compositor->registerThumbnail || !compositor->unregisterThumbnail || !compositor->updateThumbnail ||
        !compositor->sourceSize) {
        return;
    }
    for (int i = 0; i < count; i++) {
        Tile *tile = &picker->tiles[i];
        if (tile->window && !IsIconic(tile->window) &&
            FAILED(compositor->registerThumbnail(picker->window, tile->window, &tile->thumbnail))) {
            tile->thumbnail = NULL;
        }
    }
}

/**
 * @brief Gives the shape of the picture of a tile.
 * @param picker Instance.
 * @param tile Tile to measure.
 * @return Width as a percentage of the height; a fixed shape for tiles that show an icon.
 */
static int picture_ratio(const Picker *picker, const Tile *tile)
{
    SIZE source = {0, 0};
    if (!tile->thumbnail || FAILED(picker->compositor.sourceSize(tile->thumbnail, &source)) ||
        source.cx <= 0 || source.cy <= 0) {
        return ICON_TILE_RATIO;
    }
    return MulDiv(source.cx, 100, source.cy);
}

/**
 * @brief Sizes the picker for its monitor and centers it there.
 * @param picker Instance whose window is on that monitor already.
 * @param work Work area.
 * @param count Number of tiles.
 * @return false when the drawing surface could not be created.
 */
static bool arrange(Picker *picker, const RECT *work, int count)
{
    UINT dpi = GetDpiForWindow(picker->window);
    picker->scale = dpi > 0 ? (float)dpi / 96.0f : 1.0f;
    PickerMetrics metrics = {.maxWidth = MulDiv(work->right - work->left, WIDTH_SHARE_PERCENT, 100),
                             .maxHeight = MulDiv(work->bottom - work->top, HEIGHT_SHARE_PERCENT, 100),
                             .pictureHeight = ui_px(picker->scale, PICTURE_HEIGHT),
                             .minPictureHeight = ui_px(picker->scale, PICTURE_HEIGHT_MIN),
                             .caption = ui_px(picker->scale, CAPTION_HEIGHT),
                             .padding = ui_px(picker->scale, TILE_PADDING),
                             .gap = ui_px(picker->scale, TILE_GAP),
                             .header = ui_px(picker->scale, HEADER_HEIGHT)};
    int ratios[PICKER_TILE_MAX];
    for (int i = 0; i < count; i++) {
        ratios[i] = picture_ratio(picker, &picker->tiles[i]);
    }
    picker->grid = picker_grid(&metrics, ratios, count);
    picker->scroll = picker_reveal(&picker->grid, 0, picker->selected);
    int x = work->left + (work->right - work->left - picker->grid.width) / 2;
    int y = work->top + (work->bottom - work->top - picker->grid.height) / 2;
    return canvas_create(&picker->canvas, picker->grid.width, picker->grid.height) &&
           SetWindowPos(picker->window, HWND_TOPMOST, x, y, picker->grid.width, picker->grid.height,
                        SWP_NOACTIVATE);
}

Picker *picker_open(HWND owner, UINT message, const PickerSetup *setup)
{
    Picker *picker = calloc(1, sizeof *picker);
    if (!picker) {
        return NULL;
    }
    picker->owner = owner;
    picker->message = message;
    picker->attached = setup->attached;
    GetCursorPos(&picker->cursor);
    WNDCLASSEXW windowClass = {.cbSize = sizeof windowClass,
                               .style = CS_DROPSHADOW,
                               .lpfnWndProc = picker_procedure,
                               .hInstance = GetModuleHandleW(NULL),
                               .hCursor = LoadCursorW(NULL, IDC_ARROW),
                               .lpszClassName = PICKER_CLASS};
    RegisterClassExW(&windowClass);
    picker->window =
        CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, PICKER_CLASS, L"PenPane window picker", WS_POPUP,
                        setup->work.left, setup->work.top, 1, 1, NULL, NULL, windowClass.hInstance, NULL);
    if (!picker->window) {
        picker_close(picker);
        return NULL;
    }
    int count = fill_tiles(picker, setup);
    compositor_load(&picker->compositor);
    register_thumbnails(picker, count);
    if (!arrange(picker, &setup->work, count)) {
        picker_close(picker);
        return NULL;
    }
    SetWindowLongPtrW(picker->window, GWLP_USERDATA, (LONG_PTR)picker);
    if (picker->compositor.setAttribute) {
        int corners = CORNER_ROUND;
        picker->compositor.setAttribute(picker->window, CORNER_PREFERENCE_ATTRIBUTE, &corners,
                                        sizeof corners);
    }
    place_thumbnails(picker);
    ShowWindow(picker->window, SW_SHOWNOACTIVATE);
    return picker;
}

HWND picker_window(const Picker *picker)
{
    return picker->window;
}

void picker_close(Picker *picker)
{
    if (!picker) {
        return;
    }
    picker->finished = true;
    for (int i = 0; i < PICKER_TILE_MAX; i++) {
        if (picker->tiles[i].thumbnail) {
            picker->compositor.unregisterThumbnail(picker->tiles[i].thumbnail);
        }
    }
    if (picker->window) {
        DestroyWindow(picker->window);
    }
    if (picker->compositor.library) {
        FreeLibrary(picker->compositor.library);
    }
    canvas_destroy(&picker->canvas);
    free(picker);
}
