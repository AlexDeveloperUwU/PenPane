# 0101. Pixel loops work on four pixels at a time with SSE2

- Status: accepted
- Date: 2026-12-23

## Problem

With 500 elements on the screen, most of the processor time of erasing, moving and exporting went into loops that computed one pixel at a time: the distance of a pixel to a shape, its coverage and its blend.

## Decision

`canvas`, `raster`, `hatch` and `png` use SSE2 intrinsics from `emmintrin.h` for these loops. Pixels that are already fully covered, blocks without coverage and pixels that would not change are skipped.

## Why

SSE2 is part of every x86-64 processor, so there is no run-time check and no second code path; the cheapest Celeron has it. The vector code evaluates the same formulas in the same order, so the pixels are identical to the last bit. `tests/test_pixels.c` compares every loop with a plain reference.

## Alternatives rejected

- AVX2: faster on large machines, but missing on many Celeron and Pentium models, so it would need a second path and a check.
- Threads: more memory, more wake-ups, and nothing to gain on two slow cores that the compositor also needs.
- `-O2` for the rasterizer: 1.5 KB larger, no gain beyond noise after the change (2490 versus 2447 thousand cycles per event while moving).

## Consequences

A change to a formula has to be made in the vector loop and in the reference of the test. PenPane does not build for ARM without a replacement of these loops.
