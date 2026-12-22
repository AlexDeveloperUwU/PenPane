# Usage

## Start and stop

Run `PenPane.exe`. It lives in the notification area. Starting it a second time toggles drawing on the running instance. `Ctrl+Alt+Shift+Esc` always quits.

## Two modes

- **Desktop:** transparent layer over whatever is on screen. Turn drawing off and clicks pass through while annotations stay visible. Optional auto-fade clears them after a delay (`auto_fade_seconds` in the config, off by default).
- **Whiteboard:** an opaque dark canvas that has no edges. Desktop and whiteboard drawings are kept separately. Move the board with the middle mouse button, with the left button while holding the space bar, or with the hand tool (`G`); `Home` jumps back to your drawings. Copy and save as PNG include everything on the board.

## Draw on one window

In desktop mode PenPane can cover one window instead of the whole screen. It is always in one place: on the desktop or on that window.

- **Choose a window:** click the window button in the toolbar (next to the drawing button), use tray menu > Draw on window..., or press a key or pen button bound to `toggle_attach_window` (tray menu > Remap buttons > "Toggle attach window"). A picker shows every open window with a live preview; minimized ones show their icon. Click one, or move with the arrow keys or `Tab` and press `Enter`. The window you were using is already selected, so `Enter` alone takes it. `Esc`, a click outside, or the button again cancels.
- **Change or detach:** open the picker again. A pin marks the current window, and **Whole screen** goes back to the desktop. Picking a draw screen or closing the window detaches too.

The panels move next to the window, on the outside: the toolbar above it, the properties to its left and the history at the bottom left (with vertical panels, the toolbar goes to the right). Where there is no room they use another side, and around a maximized window they go inside, against its edge. Drag one and it keeps that distance until you change window or detach; your desktop positions are not changed. The panels return to those positions on the whiteboard, and while drawing is off and the window is minimized or not active.

Your drawings come along, move with the window, and stay where they are on screen when you detach. What falls outside the window is hidden, not deleted. Resizing the window does not scale them, and they do not follow scrolling. With drawing off they show only while that window is active. Minimizing the window turns drawing off; turning it on again brings the window back. The whiteboard always fills the screen.

## Tools

The application starts on the select tool, so nothing is drawn until you choose a drawing tool.

| Tool | Key | Notes |
|---|---|---|
| Selection | V | click to select, drag to move, handles to resize, Delete to remove |
| Rectangle | R | Shift makes a square |
| Ellipse | O | Shift makes a circle |
| Diamond | D | Shift makes an equal-sided diamond |
| Line | L | Shift snaps to 15 degrees; the properties panel can add one arrowhead or two |
| Arrow | A | a line that starts with an end arrowhead; hidden in the toolbar by default, show it in Settings > Toolbar |
| Pen | P or X | pressure when the tablet reports it, speed based otherwise |
| Highlighter | H | wide translucent stroke |
| Hand | G | whiteboard only: drag to move the board (space bar or the middle button do the same with any tool) |
| Laser | K | fading red trail, leaves nothing behind; after you lift the pen every stroke fades tail first, short ones too |
| Text | T | Enter adds a line, Esc finishes; pressing inside a shape (or double-clicking it with the select tool) types a label centered in the shape |
| Eraser | E | removes whole elements |
| Tool lock | Q | keep the tool after each stroke (on by default); turn it off to return to the select tool after every stroke, with every tool (pen, eraser and laser included) |

The keys 1 to 9 and 0 select the tools by their place in the toolbar (the small number on each button), so they follow the order you set in the settings. Hidden tools are skipped.

Ctrl+Z undoes, Ctrl+Y or Ctrl+Shift+Z redoes. History is unlimited.

## Floating tools and a second screen

The toolbar, the properties panel and the undo and redo panel are three separate windows. Drag any of them by its grip to another monitor. Choose the drawing screen and the tools screen from the tray menu. By default the tools are excluded from screen capture, so people watching a shared screen do not see them. Each one shows as a small handle until you click it, and an opened one folds back into its handle about a second after the pen or pointer leaves it. The pin button next to the grip keeps that panel open; the setting is remembered per panel. With drawing off only the toolbar handle is shown: click it to open the toolbar, then use its drawing button to start drawing.

## Hide, clear and settings

The undo and redo panel holds, in order: undo and redo; copy and save as PNG; the **mode button**, which switches between desktop and whiteboard (it shows the mode you are in; `toggle_mode` does the same); and the eye and trash buttons below. The gear is the second to last button of the toolbar, before the exit button, and works while drawing is off:

- **Eye:** (desktop mode only) hides every drawing so you can use the desktop, and shows them again. Nothing is deleted. The panels stay open in both states. Bind `toggle_drawings` to a pen button for a quick toggle.
- **Trash:** clears the canvas after asking "Clear canvas?". Undo brings the drawings back. The `clear` action still clears without asking.
- **Gear:** opens the settings window, which has four tabs: **General** (auto-hide, "hide panels from screenshots", pastel color row, debug log, and the two reset buttons), **Toolbar** (move each tool up or down, switch tools off to leave them out of the toolbar), **Shortcuts** (one extra shortcut per tool) and **Pen keys** (types F13 to F16 into the tablet driver's key box). A tool's extra shortcut is added to its built-in keys, which stay: on the Shortcuts tab click "Add" next to the tool, then press the key or pen button the way you want to use it (single, double or long press), or, if you cannot press it, click one of the F13 to F18 buttons that appear above the list; the cross removes it. It is the same as the tray menu's Remap buttons and the `bind = ... tool_pen` lines in the ini. "Reset all options" puts every option back to its default and keeps your button bindings, custom colors and panel positions. "Reset menu positions" puts the toolbar and the panels back at their default places. Changes are saved to `PenPane.ini`.

The settings, the "Clear canvas" question and the color picker are separate windows: opening one never closes another.

## Colors

The stroke row has five presets (light gray, red, green, blue, yellow) and a round color picker button at its end. The picker opens a small window with a brightness square, a hue strip and a hex field; the stroke (or the selected element) changes while you drag, and the drag keeps following the pointer outside the window. Click the hex field to type a color: three or six hex digits (Ctrl+V pastes), Enter applies, Esc cancels. Turn on "Pastel color row" in the settings for a second row of pastel colors. Add your own with `custom_color = #RRGGBB` lines in `PenPane.ini` (see [configuration.md](configuration.md)); they appear as an extra row.

## Debug log

If something does not work as expected, switch on "Write a debug log" in the settings (or `debug_log = true`). PenPane then writes `PenPane.log` next to the executable with one short line per event: start-up, configuration warnings, mode changes, window failures, display and lock events, tray notices and crashes. Pointer movement, drawings and typed text are never logged. The log is off by default and costs one flag test per event while off; while on it writes each line straight to the file without keeping anything in memory, and the file is capped at 1 MB (the previous file is kept as `PenPane.log.1`). Switch it off again when you are done.

## Buttons on the pen

Configure the pen buttons in the tablet driver to send rarely used keys, for example F13 and F14 (the "Pen buttons" row in the settings types them into the driver's key box for you; see [configuration.md](configuration.md)), then bind actions with the tray menu: Remap buttons, choose an action, then press the button the way you want to use it (single, double or long press). Default placeholders: F13 single undo, F13 double toggle overlay, F14 single next tool, F14 double toggle mode, F14 long clear. Details in [configuration.md](configuration.md).

## Copy and save as PNG

Use the copy and save buttons in the undo and redo panel, bind `copy_png` or `save_png`, or use the tray menu. The desktop drawing is exported with transparency, the whiteboard with its background. Save opens the system save dialog and writes the file in the background.

On the whiteboard the export always covers everything on the board plus a small margin, however far you panned (an empty board exports the screen). A board larger than 16384 pixels on a side, or 64 million pixels in total, is refused with a notice; erase or move the far-away drawings first.

Two switches in Settings, General tab, change what is exported; both are on by default. **Export the full screen or window** exports the whole draw screen in desktop mode, or the whole window while attached to one, instead of only the painted area. While attached, PenPane first brings that window to the front so other windows do not cover it; windows that are always on top can still appear. **Add desktop to exports** (desktop mode only) puts the drawing over a screenshot of what is behind it, without the overlay or the tool panels, so the PNG is opaque. The matching config keys are `export_full_screen` and `export_background`.
