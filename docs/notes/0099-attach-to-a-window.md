# 0099. The overlay can attach to one window, and is only ever in one place

- Status: accepted
- Date: 2026-12-22

## Problem

The overlay always covered a whole monitor. Annotations meant for one program stayed behind when its window moved, and floated over other programs when it was covered.

## Decision

PenPane is either on the desktop or on one window, never both. `attach.h` follows the window; `desktop_area` in `app.c` returns its visible frame instead of the monitor, and the rest of the application keeps working relative to that rectangle. The whiteboard always fills the monitor.

- **One scene.** Attaching and detaching shift the desktop scene and its whole history (`scene_translate`) by the difference between the two origins, so drawings stay where they are on screen and undo keeps working.
- **Choosing.** `toggle_attach_window` and the toolbar button take the active window; while drawing, the one that was active before. The tray menu lists open windows by name instead, because opening that menu changes the active window.
- **Visibility.** With drawing off, annotations show only while the window, or a dialog it owns, is active. PenPane's own windows do not count.
- **Ending.** Closing the window, or hiding it (programs that close to the tray), detaches and turns drawing off. The monitor the window was on becomes the draw monitor and is saved. This is an exception to note 0077: the drawings are on that monitor now, and would be out of view on another one.

## Why

Out-of-context event hooks report moves, closing and focus changes without polling, so an idle window costs nothing. They exist only while attached, and all but the focus hook are limited to the thread of the window. The hook procedure only posts one message for any number of events: hook calls arrive in nested message loops too, where drawing code must not be entered.

## Alternatives rejected

- A scene per window: "back to the desktop" would have to merge two undo histories.
- Making the overlay an owned window of the target: it ties the input queues of both programs together, so a hang in one freezes the other.
- A timer that compares window positions: wakes the processor while nothing happens.
- Scaling drawings when the window is resized: programs reflow their content, so scaled marks would not match it either.

## Consequences

Drawings made on the desktop before attaching follow the window too. What falls outside its frame is hidden, not deleted, until the window grows or PenPane detaches. The attachment is not remembered after a restart. Drawings do not follow scrolling inside the window.
