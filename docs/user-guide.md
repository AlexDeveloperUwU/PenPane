# PenPane user guide

PenPane lets you draw over whatever is on your screen, or on a blank whiteboard. This guide is for people who use it. Every setting and file format is in [configuration.md](configuration.md); how it works inside is in [architecture.md](architecture.md).

## 1. Install and start

1. Download `PenPane-Setup-<version>.exe` (installer) or `PenPane.exe` (portable) from the Releases page, with its `.sha256` file. Check it: `(Get-FileHash <file>).Hash` must equal the text in the checksum file. PenPane is not code-signed, so Windows may warn you the first time.
2. Run the installer, or put the portable `PenPane.exe` in a folder you can write to (it saves `PenPane.ini` next to itself).
3. PenPane starts in the notification area. A small toolbar handle appears on screen. Click it to open the toolbar, then click the drawing button to start drawing. Starting PenPane again toggles drawing too.
4. To quit: the exit button, the tray menu, or `Ctrl+Alt+Shift+Esc` at any time.

## 2. The screen

- **Toolbar:** tools, the gear (settings) and the exit button.
- **Properties panel:** colors, fill, width, stroke style, arrowheads, corners, opacity, fonts. It shows only what the current tool or selection supports.
- **History panel:** undo, redo, copy and save as PNG, the mode button, the eye (hide drawings) and the trash (clear).

Each panel is a handle until you click it, and folds back when you move away. The pin button next to the grip keeps a panel open. Drag a panel by its grip, also to another monitor.

## 3. Drawing

Pick a tool, then drag. The program starts on the select tool, so nothing is drawn until you choose a drawing tool.

| Tool | Key | How it works |
|---|---|---|
| Select | V | Click to select, drag to move, drag a handle to resize, Delete removes. Double-click a shape to type a label inside it. |
| Rectangle | R | Shift makes a square. |
| Ellipse | O | Shift makes a circle. |
| Diamond | D | Hidden by default. |
| Line | L | Shift snaps to 15 degrees. Add arrowheads in the properties panel. |
| Arrow | A | A line with an arrowhead at the end. Hidden by default (see section 8). |
| Pen | P or X | Follows pen pressure when your tablet reports it, speed otherwise. |
| Highlighter | H | Wide, translucent stroke. |
| Laser | K | A red trail that fades and leaves nothing behind. |
| Text | T | Click, type. Enter adds a line, Esc finishes. |
| Eraser | E | Drag across elements to remove them. |
| Hand | G | Whiteboard only: drag to move the board. Hidden by default; the select tool can move the board too (section 4). |

More keys:

- `1` to `9` and `0` pick tools by their place in the toolbar (the small number on each button).
- `Q` toggles tool lock. On (the default) the tool stays after each stroke; off, PenPane returns to Select.
- `Esc` returns to Select. `Ctrl+Z` undoes, `Ctrl+Y` or `Ctrl+Shift+Z` redoes. History is unlimited.

## 4. Desktop and whiteboard

The mode button in the history panel switches between the two. Each keeps its own drawing and history.

**Desktop** draws on a transparent layer over your screen. With drawing off, your drawings stay visible and clicks go through to the programs below. The eye hides the drawings without deleting them. Optional auto-fade (`auto_fade_seconds`) clears them after a delay.

**On one window:** to draw on a single program, click the window button in the toolbar and choose a window from the previews (`Enter` takes the one you were using). PenPane covers only that window, the panels sit around it, and your drawings move with it. With drawing off they show only while you are using that window. Click the button again and choose "Whole screen", or close the window, to go back; your drawings come back with you. "Draw on window..." in the tray menu opens the same picker, and you can bind `toggle_attach_window` to a key or pen button.

**Whiteboard** is an opaque dark canvas that has no edges. Draw as far in any direction as you like and move the board:

- hold the **middle mouse button** and drag, or
- hold the **space bar** and drag with the left button (or the pen), or
- with the **select tool**, press on an empty spot, hold still for 0.2 seconds (the cursor turns into the move cross), then drag. Moving earlier does nothing, so the board never shifts by accident; or
- pick the **hand tool** (`G`, hidden by default; switch it on in Settings > Toolbar) and drag.

`Home` brings the top-left of your drawings into view. Zoom is not available. The view is not saved when you quit.

## 5. Copy and save as PNG

Use the copy and save buttons in the history panel, the tray menu, or bound keys (`copy_png`, `save_png`).

- **Desktop:** the painted area (or the whole screen, or whole window when attached to one, with "Export the full screen or window"), with transparency, or over a screenshot of the desktop behind it when "Add desktop to exports" is on.
- **Whiteboard:** everything on the board, however far you panned, with a small margin, on the board background. An empty board exports what is on screen.

A board larger than 16384 pixels on a side (or 64 million pixels in all) cannot be exported; PenPane tells you instead of cutting it. Erase or move the far-away drawings and try again.

## 6. Colors and styles

Five stroke colors, an optional pastel row (Settings > General), a color picker with a hex field, and your own colors from `PenPane.ini` (`custom_color = #RRGGBB`). Fill supports solid, hachure and cross-hatch. Choose three widths, solid, dashed or dotted lines, round or sharp corners, opacity, and font face, size and alignment for text.

## 7. Pen buttons and shortcuts

PenPane reacts to keys and mouse buttons, so any pen with buttons works. In your tablet driver map the buttons to rarely used keys such as `F13` and `F14`. Defaults: `F13` single press undo, `F13` double toggle drawing, `F14` single next tool, `F14` double toggle mode, `F14` long clear.

- Settings > **Shortcuts** gives each tool one extra key or pen button.
- Tray > **Remap buttons** binds any action: choose it, then press the button as a single, double or long press.
- Settings > **Pen keys** types `F13` to `F16` into a driver that cannot record them.

Full list of triggers and actions: [configuration.md](configuration.md).

## 8. Settings

Open the gear. Tabs:

- **General:** auto-hide, hide the panels from screen capture, vertical menus (toolbar and history as columns), pastel colors, export options, debug log, reset buttons.
- **Toolbar:** move each tool up or down and switch tools on or off. To get a dedicated **Arrow** button, switch Arrow on here. The Line tool stays a plain line.
- **Shortcuts** and **Pen keys:** see section 7.

Changes are saved to `PenPane.ini`. You can edit the file by hand and reload it from the tray menu.

## 9. Sharing your screen

By default the toolbar and panels are excluded from screen capture, so an audience does not see them (Windows 10 version 2004 or later). Choose the screen you draw on and the screen that holds the tools from the tray menu.

## 10. When something does not work

- **I cannot click the program under my drawings:** turn drawing off (toolbar drawing button, or start PenPane again).
- **I cannot draw over an app:** programs running as administrator and exclusive full-screen games cover or block overlays. Use a borderless window, or run PenPane as administrator.
- **My pen button does nothing:** the same administrator limit applies to key bindings. Check the binding in Settings > Shortcuts.
- **I lost my drawings on the whiteboard:** press `Home`.
- **Export says the board is too large:** erase or move the far-away drawings.
- **Anything else:** turn on "Write a debug log" in Settings > General and attach `PenPane.log` to a bug report. It contains no drawings or typed text.
