/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "clipboard.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "png.h"

/**
 * @brief Allocates global memory holding a copy of data.
 * @param data Bytes to copy.
 * @param size Number of bytes.
 * @return Movable global handle or NULL.
 */
static HGLOBAL global_copy(const void *data, size_t size)
{
    HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!handle) {
        return NULL;
    }
    void *target = GlobalLock(handle);
    if (!target) {
        GlobalFree(handle);
        return NULL;
    }
    memcpy(target, data, size);
    GlobalUnlock(handle);
    return handle;
}

/**
 * @brief Hands a global memory block to the open clipboard, releasing it when the clipboard refuses it.
 * @param format Clipboard format.
 * @param handle Block to hand over, may be NULL.
 * @return true when the clipboard took ownership of the block.
 */
static bool clipboard_put(UINT format, HGLOBAL handle)
{
    if (!handle) {
        return false;
    }
    if (!SetClipboardData(format, handle)) {
        GlobalFree(handle);
        return false;
    }
    return true;
}

/** @brief Part of a canvas being exported. */
typedef struct Export {
    const Canvas *canvas;
    RECT region;
    bool opaqueBackdrop;
} Export;

/**
 * @brief Clips a region to its canvas.
 * @param canvas Canvas the region belongs to.
 * @param region Region to clip in place.
 * @return false when nothing is left.
 */
static bool clip_region(const Canvas *canvas, RECT *region)
{
    if (region->left < 0)
        region->left = 0;
    if (region->top < 0)
        region->top = 0;
    if (region->right > canvas->width)
        region->right = canvas->width;
    if (region->bottom > canvas->height)
        region->bottom = canvas->height;
    return region->right > region->left && region->bottom > region->top;
}

/**
 * @brief Converts one row of the region to straight-alpha 0xAARRGGBB pixels.
 * @param export Region being exported.
 * @param y Row inside the region.
 * @param out Receives one pixel per column.
 */
static void straight_row(const Export *export, int y, uint32_t *out)
{
    const Canvas *canvas = export->canvas;
    const uint32_t *row =
        canvas->pixels + (size_t)(export->region.top + y) * canvas->width + export->region.left;
    int width = export->region.right - export->region.left;
    for (int x = 0; x < width; x++) {
        uint32_t pixel = row[x];
        uint32_t alpha = pixel >> 24;
        if (export->opaqueBackdrop) {
            out[x] = pixel | 0xFF000000u;
        } else if (alpha == 0 || alpha == 255) {
            out[x] = pixel;
        } else {
            uint32_t red = ((pixel >> 16) & 0xFF) * 255 / alpha;
            uint32_t green = ((pixel >> 8) & 0xFF) * 255 / alpha;
            uint32_t blue = (pixel & 0xFF) * 255 / alpha;
            out[x] = alpha << 24 | (red > 255 ? 255 : red) << 16 | (green > 255 ? 255 : green) << 8 |
                     (blue > 255 ? 255 : blue);
        }
    }
}

/**
 * @brief Row source that feeds the PNG encoder from the canvas.
 * @param user Export to read.
 * @param y Row inside the region.
 * @param rgba Receives the row.
 */
static void png_row(void *user, int y, uint8_t *rgba)
{
    const Export *export = user;
    uint32_t *pixels = (uint32_t *)(void *)rgba;
    straight_row(export, y, pixels);
    int width = export->region.right - export->region.left;
    for (int x = 0; x < width; x++) {
        uint32_t pixel = pixels[x];
        pixels[x] = (pixel & 0xFF00FF00u) | (pixel & 0xFF) << 16 | ((pixel >> 16) & 0xFF);
    }
}

/**
 * @brief Encodes the region as PNG.
 * @param export Region to encode.
 * @param size Receives the PNG size in bytes.
 * @return PNG data to release with free, or NULL.
 */
static uint8_t *export_png(Export *export, size_t *size)
{
    const RECT *region = &export->region;
    return png_encode(region->right - region->left, region->bottom - region->top, png_row, export, size);
}

/**
 * @brief Builds the bitmap version of the region for applications that do not read PNG.
 * @param export Region to convert.
 * @return Movable global handle or NULL.
 */
static HGLOBAL export_dib(const Export *export)
{
    int width = export->region.right - export->region.left;
    int height = export->region.bottom - export->region.top;
    BITMAPINFOHEADER header = canvas_dib_header(width, height);
    HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, sizeof header + (size_t)width * height * 4);
    if (!handle) {
        return NULL;
    }
    uint8_t *target = GlobalLock(handle);
    if (!target) {
        GlobalFree(handle);
        return NULL;
    }
    memcpy(target, &header, sizeof header);
    uint32_t *pixels = (uint32_t *)(void *)(target + sizeof header);
    for (int y = 0; y < height; y++) {
        straight_row(export, height - 1 - y, pixels + (size_t)y * width);
    }
    GlobalUnlock(handle);
    return handle;
}

bool clipboard_save_region(const Canvas *canvas, RECT region, bool opaqueBackdrop, const wchar_t *path)
{
    if (!clip_region(canvas, &region)) {
        return false;
    }
    Export export = {canvas, region, opaqueBackdrop};
    size_t pngSize = 0;
    uint8_t *png = export_png(&export, &pngSize);
    if (!png) {
        return false;
    }
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok = false;
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        ok = WriteFile(file, png, (DWORD)pngSize, &written, NULL) && written == pngSize;
        CloseHandle(file);
        if (!ok) {
            DeleteFileW(path);
        }
    }
    free(png);
    return ok;
}

bool clipboard_copy_region(HWND owner, const Canvas *canvas, RECT region, bool opaqueBackdrop)
{
    if (!clip_region(canvas, &region)) {
        return false;
    }
    Export export = {canvas, region, opaqueBackdrop};
    size_t pngSize = 0;
    uint8_t *png = export_png(&export, &pngSize);
    HGLOBAL pngHandle = png ? global_copy(png, pngSize) : NULL;
    free(png);
    HGLOBAL dibHandle = export_dib(&export);
    if (!pngHandle && !dibHandle) {
        return false;
    }
    bool ok = false;
    if (OpenClipboard(owner)) {
        if (EmptyClipboard()) {
            ok = clipboard_put(RegisterClipboardFormatW(L"PNG"), pngHandle);
            ok = clipboard_put(CF_DIB, dibHandle) || ok;
            pngHandle = NULL;
            dibHandle = NULL;
        }
        CloseClipboard();
    }
    if (pngHandle) {
        GlobalFree(pngHandle);
    }
    if (dibHandle) {
        GlobalFree(dibHandle);
    }
    return ok;
}
