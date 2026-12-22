/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "attach.h"

#include <dwmapi.h>
#include <string.h>
#include <wchar.h>

#define CLASS_NAME_CHARS 64

/**
 * @brief Reads a window attribute from the compositor, loading its library on first use.
 * @param window Window to query.
 * @param attribute DWMWA_* value.
 * @param value Receives the attribute.
 * @param size Size of value in bytes.
 * @return false when the attribute is not available.
 */
static bool compositor_attribute(HWND window, DWORD attribute, void *value, DWORD size)
{
    typedef HRESULT(WINAPI * GetAttribute)(HWND, DWORD, PVOID, DWORD);
    static GetAttribute query;
    static bool loaded;
    if (!loaded) {
        loaded = true;
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm) {
            query = (GetAttribute)(void (*)(void))GetProcAddress(dwm, "DwmGetWindowAttribute");
        }
    }
    return query && SUCCEEDED(query(window, attribute, value, size));
}

/**
 * @brief Reads the visible frame of a window, without the invisible resize borders GetWindowRect includes.
 * @param window Window to measure.
 * @param bounds Receives the frame in screen coordinates; untouched on failure.
 * @return false when the frame is empty or cannot be read.
 */
static bool visible_frame(HWND window, RECT *bounds)
{
    RECT frame;
    if (!compositor_attribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof frame) &&
        !GetWindowRect(window, &frame)) {
        return false;
    }
    if (IsRectEmpty(&frame)) {
        return false;
    }
    *bounds = frame;
    return true;
}

/**
 * @brief Tells whether a window belongs to this process.
 * @param window Window to test.
 * @return true for PenPane's own windows.
 */
static bool is_own_window(HWND window)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    return process == GetCurrentProcessId();
}

/**
 * @brief Tells whether a window is the desktop or a taskbar.
 * @param window Window to test.
 * @return true for shell surfaces that are never a document or program window.
 */
static bool is_shell_surface(HWND window)
{
    static const wchar_t *const CLASSES[] = {L"Progman", L"WorkerW", L"Shell_TrayWnd",
                                             L"Shell_SecondaryTrayWnd"};
    wchar_t name[CLASS_NAME_CHARS];
    if (GetClassNameW(window, name, ARRAYSIZE(name)) == 0) {
        return false;
    }
    for (size_t i = 0; i < ARRAYSIZE(CLASSES); i++) {
        if (wcscmp(name, CLASSES[i]) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Tells whether the active window is the target or a dialog in its chain of owners.
 * @param active Active window.
 * @param target Attached window.
 * @return true when the target counts as active.
 */
static bool belongs_to(HWND active, HWND target)
{
    for (HWND window = GetAncestor(active, GA_ROOT); window; window = GetWindow(window, GW_OWNER)) {
        if (window == target) {
            return true;
        }
    }
    return false;
}

bool attach_begin(Attach *attach, HWND target, WINEVENTPROC procedure)
{
    memset(attach, 0, sizeof *attach);
    attach->target = target;
    if (attach_refresh(attach) != ATTACH_AVAILABLE || IsRectEmpty(&attach->bounds)) {
        memset(attach, 0, sizeof *attach);
        return false;
    }
    DWORD process = 0;
    DWORD thread = GetWindowThreadProcessId(target, &process);
    const struct {
        DWORD first;
        DWORD last;
        DWORD process;
        DWORD thread;
    } ranges[ATTACH_HOOK_COUNT] = {
        {EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, 0},
        {EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, process, thread},
        {EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, process, thread},
    };
    for (int i = 0; i < ATTACH_HOOK_COUNT; i++) {
        attach->hooks[i] = SetWinEventHook(ranges[i].first, ranges[i].last, NULL, procedure,
                                           ranges[i].process, ranges[i].thread, WINEVENT_OUTOFCONTEXT);
        if (!attach->hooks[i]) {
            attach_end(attach);
            return false;
        }
    }
    return true;
}

void attach_end(Attach *attach)
{
    for (int i = 0; i < ATTACH_HOOK_COUNT; i++) {
        if (attach->hooks[i]) {
            UnhookWinEvent(attach->hooks[i]);
        }
    }
    memset(attach, 0, sizeof *attach);
}

bool attach_event_matters(const Attach *attach, DWORD event, HWND window, LONG object)
{
    if (!attach->target) {
        return false;
    }
    return event == EVENT_SYSTEM_FOREGROUND || (window == attach->target && object == OBJID_WINDOW);
}

AttachStatus attach_refresh(Attach *attach)
{
    HWND active = GetForegroundWindow();
    if (active && !is_own_window(active)) {
        attach->inFront = belongs_to(active, attach->target);
    }
    if (!IsWindow(attach->target) || !IsWindowVisible(attach->target)) {
        return ATTACH_GONE;
    }
    if (IsIconic(attach->target)) {
        attach->inFront = false;
        return ATTACH_MINIMIZED;
    }
    visible_frame(attach->target, &attach->bounds);
    return ATTACH_AVAILABLE;
}

HWND attach_candidate(HWND active)
{
    HWND found = NULL;
    if (!active || is_own_window(active)) {
        return NULL;
    }
    for (HWND window = GetAncestor(active, GA_ROOT); window; window = GetWindow(window, GW_OWNER)) {
        if (IsWindowVisible(window) && !is_shell_surface(window)) {
            found = window;
        }
    }
    return found;
}

void attach_activate(HWND target)
{
    if (IsIconic(target)) {
        if (IsHungAppWindow(target)) {
            ShowWindowAsync(target, SW_RESTORE);
        } else {
            ShowWindow(target, SW_RESTORE);
        }
    }
    SetForegroundWindow(target);
}

/**
 * @brief Tells whether a user would recognize a window as an open one.
 * @param window Window to test.
 * @return false for tool windows, untitled or invisible ones, dialogs and PenPane itself.
 */
static bool is_open_window(HWND window)
{
    DWORD cloaked = 0;
    if ((GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0 ||
        attach_candidate(window) != window || GetWindowTextLengthW(window) == 0) {
        return false;
    }
    return !compositor_attribute(window, DWMWA_CLOAKED, &cloaked, sizeof cloaked) || cloaked == 0;
}

/**
 * @brief Stops at the first window that is open, shown and not always on top.
 * @param window Window being enumerated, front to back.
 * @param data HWND that receives it.
 * @return FALSE once found, which ends the enumeration.
 */
static BOOL CALLBACK find_frontmost(HWND window, LPARAM data)
{
    if (IsIconic(window) || (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0 ||
        !is_open_window(window)) {
        return TRUE;
    }
    *(HWND *)data = window;
    return FALSE;
}

HWND attach_frontmost(void)
{
    HWND found = NULL;
    EnumWindows(find_frontmost, (LPARAM)&found);
    return found;
}

/**
 * @brief Adds a window to the list when a user would recognize it as an open window.
 * @param window Window being enumerated.
 * @param data AttachList to extend.
 * @return FALSE once the list is full, which ends the enumeration.
 */
static BOOL CALLBACK collect_window(HWND window, LPARAM data)
{
    AttachList *list = (AttachList *)data;
    if (!is_open_window(window)) {
        return TRUE;
    }
    if (list->count == ATTACH_LIST_MAX) {
        list->more = true;
        return FALSE;
    }
    AttachChoice *choice = &list->items[list->count];
    int length = GetWindowTextW(window, choice->title, ATTACH_TITLE_CHARS);
    if (length <= 0) {
        return TRUE;
    }
    if (length == ATTACH_TITLE_CHARS - 1) {
        wmemcpy(choice->title + ATTACH_TITLE_CHARS - 4, L"...", 4);
    }
    choice->window = window;
    list->count++;
    return TRUE;
}

void attach_list(AttachList *list)
{
    memset(list, 0, sizeof *list);
    EnumWindows(collect_window, (LPARAM)list);
}
