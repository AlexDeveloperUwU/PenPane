/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file attach.h
 * @brief Follows one window of another program so that the overlay can cover it instead of a monitor.
 *
 * Everything is event driven: while attached, Windows reports moves, closing and focus changes through
 * out-of-context event hooks, so nothing runs while the window is idle.
 */
#ifndef PENPANE_ATTACH_H
#define PENPANE_ATTACH_H

#include <stdbool.h>
#include <windows.h>

#define ATTACH_HOOK_COUNT 3
#define ATTACH_LIST_MAX 64
#define ATTACH_TITLE_CHARS 80

/**
 * @brief The window the overlay is attached to; all zero when detached.
 *
 * bounds is the last visible frame in screen coordinates and stays valid while the window is minimized or
 * gone. inFront tells whether the window, or a dialog it owns, was the active one at the last refresh.
 */
typedef struct Attach {
    HWND target;
    RECT bounds;
    bool inFront;
    HWINEVENTHOOK hooks[ATTACH_HOOK_COUNT];
} Attach;

/** @brief Condition of the attached window. */
typedef enum AttachStatus {
    /** @brief The window was closed or hidden by its program. */
    ATTACH_GONE,
    ATTACH_MINIMIZED,
    ATTACH_AVAILABLE
} AttachStatus;

/** @brief An open window the user can choose. A title that does not fit ends in "...". */
typedef struct AttachChoice {
    HWND window;
    wchar_t title[ATTACH_TITLE_CHARS];
} AttachChoice;

/** @brief Open windows, front to back; more is set when some did not fit. */
typedef struct AttachList {
    AttachChoice items[ATTACH_LIST_MAX];
    int count;
    bool more;
} AttachList;

/**
 * @brief Starts following a window.
 * @param attach Receives the attachment; left all zero on failure.
 * @param target Window to follow; it must be visible and not minimized.
 * @param procedure Called on the calling thread, from its message loop, for the events attach_event_matters
 * accepts and some it does not.
 * @return false when the window is not available or Windows refused an event hook.
 */
bool attach_begin(Attach *attach, HWND target, WINEVENTPROC procedure);

/**
 * @brief Stops following and clears the attachment.
 * @param attach Attachment, may be detached already.
 */
void attach_end(Attach *attach);

/**
 * @brief Tells whether an event can change the attachment, leaving out the caret and child-control noise.
 * @param attach Current attachment.
 * @param event Event id given to the hook procedure.
 * @param window Window given to the hook procedure.
 * @param object Object id given to the hook procedure.
 * @return true when attach_refresh should run.
 */
bool attach_event_matters(const Attach *attach, DWORD event, HWND window, LONG object);

/**
 * @brief Re-reads the frame and the active state of the attached window.
 *
 * inFront is kept as it was while PenPane itself is active, because using the toolbar or drawing is not
 * leaving the window.
 * @param attach Attachment to update.
 * @return Condition of the window.
 */
AttachStatus attach_refresh(Attach *attach);

/**
 * @brief Finds the window to attach to when a given window is active: itself, or the main window of a dialog.
 * @param active Active window, may be NULL.
 * @return The window, or NULL for the desktop, the taskbar, hidden windows and PenPane's own windows.
 */
HWND attach_candidate(HWND active);

/**
 * @brief Finds the open window in front of the others, leaving out minimized and always-on-top ones.
 *
 * This is the window the user was in when Windows no longer reports an active one, as happens while a click
 * is activating PenPane.
 * @return The window, or NULL when there is none.
 */
HWND attach_frontmost(void);

/**
 * @brief Restores a window if it is minimized and makes it the active one.
 * @param target Window to bring forward.
 */
void attach_activate(HWND target);

/**
 * @brief Collects the open windows a user would recognize by name, minimized ones included.
 * @param list Receives the windows.
 */
void attach_list(AttachList *list);

#endif
