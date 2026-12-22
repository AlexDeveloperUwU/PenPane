# 0100. A picker chooses the window, and the panels dock outside it

- Status: accepted
- Date: 2026-12-22

## Problem

In 0.11.0 the window button attached to whatever PenPane believed was the active window, without showing which one. When that guess was wrong, an older window came to the front and covered the one in use. The panels stayed at their desktop positions, far from a small window or on top of its content.

## Decision

- **Picker.** The button, `toggle_attach_window` and the tray entry open one picker with live previews, laid out like Alt+Tab: one height, the real shape of each window, and balanced centered rows instead of one long line. The active window is preselected, so confirming takes one key. "Whole screen" is a tile while attached.
- **Its window.** `picker.c` owns a normal topmost window, created on opening and destroyed on closing. It posts one result to `app.c`; there is no nested message loop.
- **Docked panels.** `dock.c` is a pure function from the window frame, the work area and the panel sizes to positions. It tries each side of the window, then the space beyond another panel, then the inside edge.
- **Positions.** A drag while docked is kept as a distance from the window, for as long as PenPane is attached to it. It is never written to the configuration.
- **Which window was active.** It is also remembered when a click activates the overlay. Windows may report no foreground window at that moment, so the frontmost open window is used instead.
- **Capture.** An export brings the attached window to the front first, because the background is a photograph of the screen.

## Why

Asking costs one extra key press and removes the guess. The desktop compositor draws the previews, so PenPane copies no pixels, but it only draws into windows that are not layered, which is why the picker is not another island.

## Alternatives rejected

- Clicking the target window on screen: covered and minimized windows cannot be reached.
- Taking screenshots for the previews: slow, and out of date at once.
- Saving panel positions per window: windows have no identity that survives a restart.

## Consequences

Detaching takes two steps instead of one. Around a maximized window the panels still cover some content. Windows that are always on top can appear in a capture.
