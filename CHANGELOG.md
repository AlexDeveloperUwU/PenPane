# PenPane changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/).

## [0.12.1] - 2026-12-23

### Changed

- Translucent and highlighter strokes stay fluid however long they get, and letting go no longer causes a hitch: only the end of the stroke is repainted.
- Erasing, moving and resizing among hundreds of drawings respond much sooner. Only the areas that changed are repainted, pixels that cannot change are skipped, and far away drawings are ruled out early.
- The laser and the eraser trail use less processor time, as only the area along the trail is repainted.
- Shapes, strokes, hatched fills and colors are computed four pixels at a time, with identical pixels.
- Sizes and pictures of texts are kept while drawing instead of being computed for every repaint; the pictures are freed when PenPane is idle.
- PNG files and copies are compressed: exporting takes about a quarter of the time and less than half of the memory, and files of typical drawings are several times smaller.
- Drawings and panels follow an attached window with a third of the processor time, and move in the same step.
- Undoing and redoing a stroke repaints only the area of its ink; before, it was up to twelve times the pen width wider on each side.
- Moving the pointer while drawing no longer recomputes the panels, which cannot change until the button is released.

### Fixed

- Repainting part of a text darkened the edges of its letters a little more each time, for example while erasing or moving something next to it.

### Performance

Simulated on a development PC (Ryzen 5 1600, 2560x1440 at 170 Hz) with PenPane limited to two processor cores; not measured on a slow computer. Medians of five alternating runs. Method and all numbers: [docs/measurements.md](https://github.com/AlexDeveloperUwU/PenPane/blob/main/docs/measurements.md).

Time from moving the pointer to the picture being handed to Windows, and processor work for each pointer move:

| Scenario | Median before | Median after | Slowest 5 percent before | Slowest 5 percent after | Processor work |
|---|---|---|---|---|---|
| Opaque stroke | 3.3 ms | 3.2 ms | 5.9 ms | 5.8 ms | -19% |
| Translucent stroke | 7.3 ms | 3.2 ms | 18.3 ms | 5.8 ms | -94% |
| Highlighter | 35.1 ms | 3.3 ms | 63.9 ms | 5.9 ms | -95% |
| Opaque stroke over 500 drawings | 3.2 ms | 3.2 ms | 5.9 ms | 5.8 ms | -20% |
| Highlighter over 500 drawings | 117 ms | 3.4 ms | 193 ms | 6.0 ms | -93% |
| Drawing a rectangle over 500 drawings | 5.1 ms | 3.7 ms | 8.3 ms | 6.4 ms | -63% |
| Moving among 500 drawings | 10.0 ms | 9.6 ms | 16.7 ms | 12.3 ms | -65% |
| Resizing among 500 drawings | 15.0 ms | 9.7 ms | 23.0 ms | 12.4 ms | -48% |
| Erasing among 500 drawings | 95.8 ms | 4.3 ms | 188 ms | 7.2 ms | -73% |
| Laser | 4.9 ms | 4.3 ms | 8.2 ms | 7.2 ms | -34% |
| Eraser trail | 3.6 ms | 3.4 ms | 6.2 ms | 6.1 ms | -31% |
| Whiteboard pan with 500 drawings | 19.6 ms | 18.3 ms | 25.6 ms | 24.5 ms | -14% |
| Following an attached window | 2.8 ms | 2.3 ms | 3.3 ms | 2.7 ms | -65% |

Other actions, with 500 drawings on the screen:

| Action | Before | After |
|---|---|---|
| Letting go of the pen | 107 ms | 35 ms |
| Letting go of the highlighter | 117 ms | 0.6 ms |
| Letting go of the eraser | 92 ms | 28 ms |
| Undo | 2.3 ms | 0.5 ms |
| Redo | 2.5 ms | 0.6 ms |
| Undoing a clear | 158 ms | 52 ms |
| Turning drawing off or on | 186 ms | 82 ms |
| PNG export, time | 456 ms | 103 ms |
| PNG export, peak memory | 89 MB | 38 MB |
| PNG export, file size | 14.1 MB | 3.0 MB |
| Copy as image, time | 461 ms | 114 ms |
| Copy as image, peak memory | 89 MB | 50 MB |

Unchanged: startup time, memory while drawing or hidden, and no processor time when idle. The program file is 8.7 KB larger.

## [0.12.0] - 2026-12-22

### Added

- A window picker with live previews. The window button, `toggle_attach_window` and "Draw on window..." in the tray menu open it; choose with the mouse or the keyboard. The window you were using is preselected, and "Whole screen" goes back to the desktop.
- The panels sit around the attached window, on the outside, and follow it. Dragging one keeps its distance from the window and does not change your desktop positions.

### Changed

- The window button and `toggle_attach_window` open the picker instead of attaching or detaching at once. The list of window names in the tray menu is gone.
- Copying or saving as PNG while attached brings that window to the front first, so other windows do not cover it. The setting is now called "Export the full screen or window".

### Fixed

- After switching programs while drawing and clicking the canvas, attaching or turning drawing off brought back an older window, which could cover the one in use.
- After clicking the canvas, the overlay could end up above the panels, so clicks on the toolbar did nothing.

## [0.11.0] - 2026-12-22

### Added

- Draw on one window instead of the whole screen. The new window button in the toolbar, or the bindable action `toggle_attach_window`, attaches PenPane to the active window; "Draw on window" in the tray menu lists the open windows by name. The drawings move with the window and, with drawing off, show only while it is active. Detach the same way, or close the window, and PenPane goes back to the whole screen with your drawings.

## [0.10.0] - 2026-12-09

### Added

- Vertical menus: the toolbar and the history panel can stack their buttons in a column instead of a row. Switch it on in Settings > General or with `ui_vertical = true`.

## [0.9.2] - 2026-12-03

### Changed

- The app embeds a manifest (per-monitor DPI, supported OS) instead of setting DPI awareness in code.
- README: downloaded files are not code-signed and must be unblocked (`Unblock-File`) before double-clicking.

### Fixed

- The installer updates over a running PenPane: it ends the process by its install path and, when the executable is still locked, renames it aside before writing the new one.

## [0.9.1] - 2026-12-03

### Changed

- Moving the whiteboard is much smoother: the board scrolls the pixels already on screen and repaints only the strip that comes into view.
- The select tool moves the board after holding still for 0.2 seconds on empty board instead of half a second.

### Fixed

- The move cursor stayed on screen after lifting the pen or releasing the button at the end of a board drag.
- Tearing while dragging the board or moving or resizing an item: these updates now wait for the display refresh. Drawing strokes are unaffected.

## [0.9.0] - 2026-12-03

### Added

- An infinite whiteboard. Move the board with the middle mouse button, the space bar plus the left button, a drag after holding still for half a second on empty board with the select tool, or the new hand tool (`G`); `Home` shows your drawings again. Copy and save as PNG now include everything on the board, with a margin, and refuse boards larger than 16384 pixels on a side or 64 million pixels with a notice.
- An optional Arrow tool (`A`, `tool_arrow`) that draws a line with an end arrowhead. It is hidden by default; switch it on in Settings > Toolbar. Configuration files from 0.8 do not list it, so it appears for them until `arrow` is added to `hidden_tools`.
- A hand tool (`G`, `tool_hand`) for moving the whiteboard. It is hidden by default; switch it on in Settings > Toolbar.
- A user guide, `docs/user-guide.md`.

### Changed

- The Line tool shows a plain line instead of an arrow, so it is no longer mistaken for the arrow.
- `arrow` and `tool_arrow` are real tool and action names again instead of aliases of `line`.
- The tool tables in the README and `docs/usage.md` and the `default_tool` and `tool_order` entries in `docs/configuration.md` list the highlighter, arrow and hand tools.

## [0.8.0] - 2026-11-25

### Added

- A Corners option (round or sharp) for rectangles.
- Fill styles for rectangles, ellipses and diamonds: solid, hachure and cross-hatch.
- Text alignment (left, center, right).
- Text inside shapes: click a shape with the text tool, or double-click it with the select tool.

### Changed

- The line and arrow tools are one Line tool (`L`) with an arrowheads option: none, end or both. The old `arrow` and `tool_arrow` names in the config still work.
- The settings dialog has consistent spacing, fonts and a fixed size across tabs.

### Fixed

- The Opacity title in the properties panel was erased by its value label.
- The toolbar went off-center when tools were hidden or shown.
- After copying a screenshot with the desktop included, the panels looked faded and ignored clicks; the overlay's input window ended up above them. The panels are raised again and keep their collapsed state.

## [0.7.2] - 2026-11-24

### Added

- Tests for hit testing, geometry, the PNG encoder and the array growth helper. The test script has a `-Sanitize` mode that runs them under AddressSanitizer and UBSan, and CI runs it.
- A weekly and per-push CodeQL analysis.

### Changed

- The PNG encoder, bitmap header and array growth code are shared instead of duplicated, and pi and the arrowhead size are defined once.

## [0.7.1] - 2026-11-24

### Changed

- A second PNG export or clipboard copy while one is still running is refused with a notice instead of silently replacing the first. A save path longer than the Windows limit is refused instead of being cut short.
- A settings file larger than 256 KB is reported as unreadable and left untouched, instead of being read in part and later overwritten.
- The installer's `/D=` switch needs a full folder path.

### Fixed

- After an out-of-memory error, undo and redo no longer replay a history that does not match the drawing; the history is dropped instead.
- A failed settings save, a missing toolbar and a mouse hook that could not be installed are now reported to the user.
- A negative screen index in the tray menu no longer breaks the radio check, and colors from out-of-range values are clamped.

## [0.7.0] - 2026-11-24

### Added

- Font size for text: S, M, L and XL (16, 20, 28 and 36 px), with M as the default. It replaces the Stroke width row for text, which used to drive the size indirectly.

### Changed

- The Font row in the properties panel is three icon boxes under a title that names the selected font, for example "Font - Handwritten".

### Fixed

- A tool missing from a saved `tool_order` is now placed after the tool that precedes it in the default order, not at the end. Existing configs now show the highlighter right after Pen.

## [0.6.0] - 2026-11-23

### Added

- Highlighter tool (key `H`, action `tool_highlighter`), placed after Pen in the default toolbar. It draws constant-width strokes at three wide presets and is always translucent, so text underneath stays readable even at 100% opacity. Stroke color and the opacity slider still apply; there is no pressure or variable-width option.

### Changed

- The Diamond tool is hidden from the toolbar by default, which frees a number-key slot. Its `D` shortcut and `tool_diamond` still work, and saved `hidden_tools` settings are kept.
- The Normal text face is now Bahnschrift (falls back to Segoe UI) and the Legible face is Cascadia Mono (falls back to Consolas, then Segoe UI).

## [0.5.0] - 2026-11-23

### Added

- Settings > General has two export switches, both on by default. "Export the full screen" exports the whole draw screen instead of only the painted area, in both modes. "Add desktop to exports" (desktop mode) puts the drawing over a screenshot of the desktop behind it, without the overlay or the tool panels. Config keys `export_full_screen` and `export_background`.

### Fixed

- Copying a drawing with the desktop background on no longer leaves keyboard focus on the window underneath, which sent the next paste to that window.

## [0.4.0] - 2026-11-23

### Added

- Installer, `PenPane-Setup-<version>.exe`, written in C: a wizard with welcome, license, folder and options, progress and finish pages. It installs per user to `%LOCALAPPDATA%\Programs\PenPane` without administrator rights, adds a Start menu shortcut and a Settings > Apps entry, and can add a desktop shortcut and start with Windows. `/S` installs silently, `/D=<folder>` picks the folder and `Uninstall.exe` removes everything.
- `scripts\package.ps1` builds the installer next to the portable `PenPane.exe` and writes a checksum for each.
- Releases now publish the installer and its checksum beside the portable executable.

### Changed

- PenPane quits when its window receives a close request, so the installer can replace a running copy cleanly.

## [0.3.0] - 2026-11-23

### Added

- Diamond tool (D) and an arrowhead choice (one head or two).
- Colour picker window with a brightness square, hue strip and hex field (type or paste), and a boxed picker button.
- Settings window with four tabs: General, Toolbar, Shortcuts and Pen keys.
- One extra shortcut per tool (Shortcuts tab): learn a key or pen button, or pick F13 to F18 with a click. The built-in keys stay.
- Pen keys tab: types F13 to F16 into the focused window, so a tablet driver's key box can record keys the keyboard does not have.
- Optional debug log (`debug_log`, off by default), capped at 1 MB and rotated to `PenPane.log.1`.
- "Reset all options" and "Reset menu positions" buttons.
- Release workflow that publishes a GitHub release for each version on `main`, and issue templates for documentation, hardware compatibility and questions.

### Changed

- The program, its configuration and its log are now `PenPane.exe`, `PenPane.ini` and `PenPane.log`.
- The app starts on the select tool.
- Tool lock now applies to every tool, pen, eraser and laser included, and is on by default.
- The desktop/whiteboard button moved to the bottom panel, and the settings gear moved to the end of the toolbar.
- Settings, Clear canvas and the colour picker are separate windows with rounded corners, a title band and more room.
- The eye button hides everything except itself and restores each panel to its previous open or closed state.
- Digit keys follow the toolbar order.
- New default colours: yellow added, red improved, softer pastel row.
- Short or quick laser strokes now fade tail first, like long ones.

### Fixed

- The laser and eraser fade animation froze while the pen or mouse kept moving, because its timer was reset on every redraw.
- Colour picker drags keep following the pointer outside the window.
- The 0.2.0 note "drawing memory about 16 MB to 2-5 MB" no longer holds: drawing mode now uses a full-monitor surface.

## [0.2.0] - 2026-11-22

- Renamed from Ink to PenPane (note 0091): `penpane.exe`, `penpane.ini`, window and synchronization object names, tray tooltip and registry value. An existing `ink.ini` next to the executable is copied to `penpane.ini` once (note 0092).

### Added

- Copy and Save buttons in the history panel, a Save drawing as PNG action (`save_png`) and a tray entry; the file dialog loads lazily.
- Text fonts: Handwritten, Normal (Segoe UI) and Legible (Atkinson Hyperlegible when installed, otherwise Verdana), chosen from a Font row in the properties panel.
- Laser Trace or Pointer option (`laser_pointer` in the configuration); pointer mode shows a dot that follows the pen or mouse.
- The toolbar starts expanded and folds away after the first hover, so the app is noticeable on dark backgrounds.
- Clearer drawing and interaction mode icons, placed first on the toolbar.
- Application icon and version information (`res/penpane.rc`, `res/penpane.ico`, `scripts/make-icon.ps1`); the tray tooltip shows the version.
- Public repository files: README, license (GPL-3.0-or-later, note 0093), contributing guide, code of conduct, security policy, issue and pull request templates, CI and release workflows, Doxyfile, `docs/README.md`.
- Panels open on click instead of hover, close shortly after the pointer leaves, and each has a pin button that keeps it open (saved as toolbar_pinned, properties_pinned, history_pinned).

- Transparent full-screen overlay with an anti-aliased software rasterizer and an alpha-1 backdrop that keeps drawing mode hit-testable while passthrough lets clicks reach the apps below.
- Desktop and whiteboard modes with separate scenes and unlimited undo and redo.
- Tools: selection (move, resize, delete), rectangle, ellipse, arrow, line, pen, laser, text and eraser, with Excalidraw's shortcuts and tool lock.
- Pen model measured against Excalidraw: constant width, or real device pressure when reported.
- Binding system: global hotkeys, single, double and long gestures, mouse buttons, learn mode and a plain-text configuration file.
- Floating toolbar, properties panel and history panel in Excalidraw dark style. They can be moved to another monitor, collapse after inactivity and are excluded from screen capture by default.
- Tray icon and menu: mode, drawing screen, tools screen, capture exclusion, remap buttons, copy as PNG, reload and open config, start with Windows (off by default).
- Single instance (a second launch toggles drawing), emergency exit hotkey, crash filter, display change, resume and unlock handling.
- Copy the drawing to the clipboard as PNG and bitmap.
- Documentation, decision notes and unit tests for the scene, controller, gestures and configuration.

### Changed

- Drawing mode keeps a visual surface sized to the annotations plus a constant-alpha input window (drawing memory about 16 MB to 2-5 MB); copying as PNG allocates only the annotation extent.
- The laser fade is linear instead of holding full width before vanishing.
- Passthrough keeps a surface only as large as the annotations; memory is trimmed whenever the app is idle (hidden working set 10 MB to 0.3 MB).
- Rasterizer fast paths and a size-optimized build (99 KB release executable, faster startup).
- Text services are disabled when only plain Latin keyboard layouts are installed.

- Tool lock is on by default so the pen stays selected between strokes.

### Fixed

- The eraser leaves no trace after the pen is lifted.
- Short laser strokes and taps now fade completely and reach the release position instead of stopping partway.
- Display changes, Explorer restarts and resume are now received (hidden top-level window); the tray icon is retried when registration fails.
- Emergency exit has a fallback chain and reports when it is degraded.
- Plain typing keys can no longer be bound as global hotkeys.
- An unreadable configuration file is never overwritten with defaults.
- Stuck mouse bindings are recovered on resume, unlock and lock; saves and PNG encoding no longer block the mouse hook.
- Slider drags are one undo step; clipboard export no longer clears the clipboard on failure; out-of-memory in the scene no longer leaves dangling elements.

- Pen strokes now end at the release position.
- Undo, redo and clear no longer leave ghost selection boxes.
- The overlay is re-asserted as topmost when drawing ends.
- The test build defines `UNICODE` so every test links.
