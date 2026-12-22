/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file picker.h
 * @brief Grid of live window thumbnails to choose the window to draw on.
 *
 * It exists only while it is open. The compositor draws the thumbnails, so nothing is copied or polled.
 */
#ifndef PENPANE_PICKER_H
#define PENPANE_PICKER_H

#include "attach.h"

/** @brief How the picker ended; sent as the wParam of the result message. */
typedef enum PickerChoice {
    PICKER_CANCELLED,
    PICKER_WHOLE_SCREEN,
    /** @brief The lParam of the result message is the chosen window. It may have closed since. */
    PICKER_WINDOW
} PickerChoice;

/** @brief What the picker offers. */
typedef struct PickerSetup {
    const AttachList *windows;
    /** @brief Window selected at first; the frontmost one when it is not listed. */
    HWND selected;
    /** @brief Window marked as current, or NULL. With one set, a "Whole screen" tile comes first. */
    HWND attached;
    /** @brief Work area to center in. */
    RECT work;
} PickerSetup;

/** @brief Opaque instance. */
typedef struct Picker Picker;

/**
 * @brief Shows the picker without activating it.
 *
 * It ends with exactly one posted message: a choice, or PICKER_CANCELLED on Escape or when it stops being the
 * active window. The owner then calls picker_close.
 * @param owner Window that receives the result.
 * @param message Result message id.
 * @param setup What to offer; copied. There must be at least one window or an attached one.
 * @return New instance, or NULL when it could not be created.
 */
Picker *picker_open(HWND owner, UINT message, const PickerSetup *setup);

/**
 * @brief Returns the window to activate so that the picker receives the keyboard.
 * @param picker Instance.
 * @return Window handle.
 */
HWND picker_window(const Picker *picker);

/**
 * @brief Closes the picker without sending a result.
 * @param picker Instance, may be NULL.
 */
void picker_close(Picker *picker);

#endif
