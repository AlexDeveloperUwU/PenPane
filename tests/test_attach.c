/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>

#include "../src/attach.h"

#define EVENT_WAIT_MS 2000

/** @brief Attachment the hook procedure filters for, and how many events mattered. */
static Attach attached;
static int events;

/**
 * @brief Counts the events that would make the application refresh.
 */
static void CALLBACK count_event(HWINEVENTHOOK hook, DWORD event, HWND window, LONG object, LONG child,
                                 DWORD thread, DWORD time)
{
    (void)hook;
    (void)child;
    (void)thread;
    (void)time;
    if (event != EVENT_SYSTEM_FOREGROUND && attach_event_matters(&attached, event, window, object)) {
        events++;
    }
}

/**
 * @brief Runs the message loop until an event mattered or the wait is over, then resets the counter.
 * @return true when an event arrived.
 */
static bool wait_for_event(void)
{
    ULONGLONG end = GetTickCount64() + EVENT_WAIT_MS;
    while (events == 0 && GetTickCount64() < end) {
        MSG message;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageW(&message);
        }
    }
    bool arrived = events > 0;
    events = 0;
    return arrived;
}

/**
 * @brief Creates a tiny visible window without taking the focus.
 * @return Window handle.
 */
static HWND make_window(void)
{
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"PenPane test", WS_POPUP,
                                  10, 10, 40, 30, NULL, NULL, GetModuleHandleW(NULL), NULL);
    assert(window);
    ShowWindow(window, SW_SHOWNOACTIVATE);
    return window;
}

/** @brief The frame follows moves and resizes, and the hooks report them. */
static void test_follows_window(void)
{
    HWND window = make_window();
    assert(attach_begin(&attached, window, count_event));
    RECT expected = {10, 10, 50, 40};
    assert(EqualRect(&attached.bounds, &expected));

    SetWindowPos(window, NULL, 60, 70, 80, 50, SWP_NOZORDER | SWP_NOACTIVATE);
    assert(wait_for_event());
    assert(attach_refresh(&attached) == ATTACH_AVAILABLE);
    SetRect(&expected, 60, 70, 140, 120);
    assert(EqualRect(&attached.bounds, &expected));

    attach_end(&attached);
    assert(!attached.target && !attached.hooks[0]);
    DestroyWindow(window);
}

/** @brief Minimizing keeps the last frame; closing and hiding both end the attachment. */
static void test_minimized_and_gone(void)
{
    HWND window = make_window();
    assert(attach_begin(&attached, window, count_event));
    RECT before = attached.bounds;
    ShowWindow(window, SW_SHOWMINNOACTIVE);
    assert(attach_refresh(&attached) == ATTACH_MINIMIZED);
    assert(EqualRect(&attached.bounds, &before) && !attached.inFront);
    Attach refused;
    assert(!attach_begin(&refused, window, count_event) && !refused.target);
    ShowWindow(window, SW_SHOWNOACTIVATE);
    assert(attach_refresh(&attached) == ATTACH_AVAILABLE);
    ShowWindow(window, SW_HIDE);
    assert(attach_refresh(&attached) == ATTACH_GONE);
    ShowWindow(window, SW_SHOWNOACTIVATE);
    events = 0;
    DestroyWindow(window);
    assert(wait_for_event());
    assert(attach_refresh(&attached) == ATTACH_GONE);
    attach_end(&attached);
}

/** @brief The desktop, the taskbar, PenPane's own windows and closed windows are never attached to. */
static void test_candidates(void)
{
    assert(!attach_candidate(NULL));
    assert(!attach_candidate(GetShellWindow()));
    assert(!attach_candidate(FindWindowW(L"Shell_TrayWnd", NULL)));
    HWND window = make_window();
    assert(!attach_candidate(window));
    DestroyWindow(window);
    assert(!attach_candidate(window));
}

/** @brief Every listed window has a title and is one that can be attached to. */
static void test_list(void)
{
    static AttachList list;
    attach_list(&list);
    assert(list.count >= 0 && list.count <= ATTACH_LIST_MAX);
    for (int i = 0; i < list.count; i++) {
        assert(list.items[i].window && list.items[i].title[0]);
    }
}

/** @brief Child controls and the caret are ignored, focus changes are not, and nothing matters detached. */
static void test_event_filter(void)
{
    HWND target = (HWND)(INT_PTR)0x1234;
    Attach attach = {.target = target};
    assert(attach_event_matters(&attach, EVENT_OBJECT_LOCATIONCHANGE, target, OBJID_WINDOW));
    assert(!attach_event_matters(&attach, EVENT_OBJECT_LOCATIONCHANGE, target, OBJID_CARET));
    assert(!attach_event_matters(&attach, EVENT_OBJECT_LOCATIONCHANGE, NULL, OBJID_WINDOW));
    assert(attach_event_matters(&attach, EVENT_SYSTEM_FOREGROUND, NULL, OBJID_WINDOW));
    Attach none = {0};
    assert(!attach_event_matters(&none, EVENT_SYSTEM_FOREGROUND, target, OBJID_WINDOW));
}

int main(void)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    test_event_filter();
    test_follows_window();
    test_minimized_and_gone();
    test_candidates();
    test_list();
    puts("attach tests passed");
    return 0;
}
