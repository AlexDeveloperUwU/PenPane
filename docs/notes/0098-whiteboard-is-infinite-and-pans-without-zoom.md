# 0098. The whiteboard is infinite and pans, without zoom

- Status: accepted
- Date: 2026-12-03

## Problem

The whiteboard was one monitor-sized surface. Drawings could not leave the screen, and an export was cut to the screen even when the board held more.

## Decision

Whiteboard elements live in board coordinates, which are unbounded. A `Viewport` (`viewport.h`) holds the board position shown at the top-left corner of the screen. The overlay stays a full-monitor window; its canvas origin is the viewport position, so the renderer, the dirty regions and the controller keep working in one coordinate system. `Overlay.pannable` tells the presenter to keep the window on the monitor instead of moving it to the canvas origin. Pointer samples add the canvas origin on the whiteboard.

The board is moved by dragging with the middle button, with the left button while the space bar is held, or with the left button using the hand tool (`G`). `Home` shows the top-left of the content. Panning repaints the whole surface only while dragging.

Export on the whiteboard covers every element plus a 24 px margin (an empty board exports what is on screen). It is limited to 16384 px per side and 64 million pixels; beyond that the export is refused with a notice instead of being cut.

## Why

Keeping the canvas the size of the screen and shifting its origin costs no extra memory, adds no idle work, and needs no change in the rasterizer or hit testing. Each pan step is one full repaint of one screen, the cost of one mode switch.

## Alternatives rejected

- Zoom as well: it touches pen widths, hit tolerances, text size and export scale; not needed for the goal.
- Moving every element when panning: it would invalidate the undo history.
- A canvas as large as the content: memory grows with the board and a stroke far away would reallocate it.

## Consequences

Desktop mode is unchanged. The view is kept while the app runs, not saved. A board larger than the export limits cannot be exported until parts are erased.
