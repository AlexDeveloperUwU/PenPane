# 0104. Windows that belong together move in one batch

- Status: accepted
- Date: 2026-12-23

## Problem

Following an attached window moved the input window, the drawing and three panels one after another, and sent all pixels of the drawing to the compositor again although only the position had changed.

## Decision

`window_moves` collects the moves and carries them out with `DeferWindowPos`. The surface is not presented when only its position changes. The moves do not ask for a redraw, which layered windows never need.

## Why

Each separate move makes the window manager recompute the visible regions of all windows. Together they need 1.0 instead of 3.1 ms, and the drawing no longer runs ahead of the panels.

## Alternatives rejected

- Moves one by one without redraw: 5.4 instead of 3.0 million cycles per move.
- `SWP_NOSENDCHANGING`: 22 percent more expensive.
- `SWP_NOCOPYBITS` and `SWP_NOOWNERZORDER`: no difference.

## Consequences

When the system refuses a batch, the windows are moved one by one. When that fails too, the surface is presented, which also places the window.
