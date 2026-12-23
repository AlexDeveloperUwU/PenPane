# 0102. Changes are repainted in parts that follow the ink

- Status: accepted
- Date: 2026-12-23

## Problem

One rectangle collected everything that changed. A curved laser trail, a long highlighter stroke or two erased shapes in opposite corners made that rectangle nearly as large as the screen, and everything inside it was drawn again for every pointer event. A highlighter stroke over 500 elements needed 61 ms per event.

## Decision

`Dirty` keeps up to 32 rectangles next to their union. A rectangle joins another one when that repaints no more pixels, or when all places are taken. `app_flush` repaints each part; the window is still updated once, with the union. Trails report one rectangle for every six points, a translucent stroke only its end, and an element the area its ink can reach (`element_ink_bounds`). `dirty_simplify` returns to the union when the parts are not at least a quarter smaller, because overlapping parts are painted twice.

## Why

The cost of an event has to depend on what changed, not on how far apart the changes are. Repainting a part gives exactly the pixels of a full repaint, because masks do not depend on the clip; tests compare both for trails and strokes.

## Alternatives rejected

- One update of the window for each part: 3 percent more processor time and 0.3 ms more latency for the laser, and the parts could appear in different frames.
- Parts of three points and 64 rectangles: the laser got 6 percent slower.
- Parts along a finished opaque stroke or one that is undone: no gain for a stroke that weaves over the screen, and clearing the screen got a third slower.
- A surface that is only as large as the stroke: dropped earlier because it stuttered.

## Consequences

Code that draws has to give the same pixels for any clip rectangle. An opaque stroke is still repainted in one piece when it ends, because its edges were blended step by step while drawing; over 500 elements this takes about 35 ms on the development machine.
