# Measurements

How fast and how light PenPane is, one section per optimization pass, newest first. Numbers of different passes are not comparable: machine load, scenes and methods differ.

## Pass of 0.12.1 (December 2026)

Goal: a fanless Celeron with 4 GB of memory. No such computer was available, so **everything here was simulated on one development PC**: Ryzen 5 1600, 32 GB, RX 580, 2560x1440 at 170 Hz, Windows 11. Compared are version 0.12.0 plus the commits up to `d0ef894` (before) and `b94d9b3` (after).

### Method

- A throwaway copy of `src` was patched with `QueryPerformanceCounter` around the pointer handler, the present call and the commands, and with counters for presents, dirty and cleared pixels and allocations. A driver moves the real pointer every 4 ms (1200 moves for strokes and trails, 600 for shapes, 400 for the pan, 500 for the attached window). The same patch and compiler flags were used before and after.
- Latency is the time from `SetCursorPos` to the return of the present call that shows the position. It does not include the compositor and the display. Windows merges pointer moves until the next refresh, which alone takes about 3.2 ms in the middle here; nothing in PenPane can go below that.
- Every number is the median of five runs, alternating between both builds. The speed of the machine drifts between sessions, so only numbers of the same session are compared.
- **Two cores**: affinity to two logical processors of different cores, set before the first instruction and read back.
- **Cap**: the same plus a job object with a hard limit of a quarter of one core. It lets the process run in bursts, so only total times are used. Moves are sent as messages and none is merged, so both builds do the same work.
- **No limits**: neither of them.
- `dwm.exe` is outside of all limits and is reported on its own.
- Final pictures: with 500 elements the pictures after drawing differ from the old build in exactly one step, the fix for texts that were blended twice when only a part of them was repainted; the new picture is the one of a full repaint. Finished scenes are identical between a partial and a full repaint, 400 images decode to the same pixels with the old and the new PNG encoder, 6 million hit tests agree with the old code, and the seven previews have identical pixels (the files differ, as they are compressed now).

### Drawing, two cores

| Scenario | Latency median (ms) | p95 | Worst | Thousand cycles per event | Dirty pixels per event | Presents | `dwm.exe` CPU (ms) |
|---|---|---|---|---|---|---|---|
| Opaque stroke | 3.26 to 3.22 | 5.86 to 5.85 | 12.0 to 11.2 | 569 to 462 | 5,738 to 1,384 | 814 to 815 | 1,266 to 1,250 |
| Translucent stroke | 7.27 to 3.22 | 18.3 to 5.85 | 23.5 to 11.3 | 8,198 to 470 | 471,300 to 1,386 | 752 to 814 | 1,859 to 1,188 |
| Highlighter stroke | 35.1 to 3.28 | 63.9 to 5.92 | 78.0 to 12.0 | 12,170 to 669 | 277,700 to 2,676 | 321 to 814 | 1,266 to 1,250 |
| Opaque stroke, 500 elements | 3.24 to 3.21 | 5.86 to 5.85 | 12.2 to 12.1 | 576 to 462 | 5,737 to 1,386 | 814 to 814 | 1,281 to 1,234 |
| Highlighter, 500 elements | 117 to 3.41 | 193 to 6.00 | 234 to 12.0 | 12,860 to 918 | 58,330 to 2,676 | 82.0 to 814 | 812 to 1,234 |
| Drawing a rectangle, 500 elements | 5.05 to 3.71 | 8.27 to 6.42 | 9.84 to 7.14 | 4,524 to 1,675 | 20,990 to 20,990 | 408 to 408 | 656 to 641 |
| Moving, 500 elements | 10.0 to 9.59 | 16.7 to 12.3 | 23.6 to 12.9 | 7,204 to 2,499 | 25,340 to 26,650 | 387 to 408 | 688 to 703 |
| Resizing, 500 elements | 15.0 to 9.73 | 23.0 to 12.4 | 24.4 to 13.2 | 8,162 to 4,220 | 32,980 to 55,510 | 269 to 408 | 609 to 703 |
| Erasing, 500 elements | 95.8 to 4.27 | 188 to 7.22 | 222 to 9.30 | 12,870 to 3,430 | 50,490 to 77,720 | 85.0 to 506 | 391 to 688 |
| Laser | 4.86 to 4.29 | 8.20 to 7.17 | 10.8 to 9.52 | 5,127 to 3,396 | 613,900 to 614,500 | 1,010 to 1,010 | 2,141 to 1,984 |
| Eraser trail | 3.60 to 3.43 | 6.25 to 6.06 | 8.27 to 8.95 | 1,716 to 1,189 | 145,100 to 146,500 | 1,010 to 1,010 | 1,469 to 1,484 |
| Whiteboard pan, 500 elements | 19.6 to 18.3 | 25.6 to 24.5 | 36.9 to 27.3 | 7,303 to 6,273 | 1,336,000 to 1,502,000 | 145 to 163 | 719 to 859 |
| Following a window | 2.85 to 2.31 | 3.31 to 2.69 | 4.69 to 3.71 | 9,394 to 3,305 | 700,000 to 0.00 | 500 to 0.00 | 2,000 to 1,500 |

Before, 500 elements and a highlighter or the eraser left most moves without a picture of their own (82 and 85 presents); now every refresh gets one. That is also why `dwm.exe` works more in those rows, and why resizing reports more pixels per event. The dirty area of the laser, the eraser trail and erasing is the union that is sent to the compositor; the area that is painted again went from 614 to 129, 145 to 36 and 53 to 25 thousand pixels per event.

Letting go of the button took (ms, before to after): opaque 9.8 to 6.0, translucent 9.5 to 0.64, highlighter 37.8 to 0.69; over 500 elements opaque 107 to 35, highlighter 117 to 0.57, eraser 92 to 28.

### Drawing, total time with the cap and without limits

| Scenario | Cap: wall time (ms) | Cap: CPU (ms) | Cap: `dwm.exe` CPU (ms) | No limits: latency median (ms) | p95 | Worst | CPU (ms) |
|---|---|---|---|---|---|---|---|
| Opaque stroke | 340 to 321 | 156 to 125 | 156 to 94.0 | 3.17 to 3.19 | 5.80 to 5.83 | 12.3 to 12.2 | 219 to 125 |
| Translucent stroke | 20,220 to 324 | 5,234 to 156 | 3,516 to 125 | 7.22 to 3.12 | 18.9 to 5.80 | 24.9 to 11.5 | 3,047 to 93.8 |
| Highlighter stroke | 152,600 to 613 | 39,360 to 234 | 18,700 to 156 | 34.7 to 3.25 | 64.2 to 5.87 | 78.4 to 12.4 | 4,531 to 172 |
| Opaque stroke, 500 elements | 657 to 324 | 172 to 141 | 172 to 109 | 3.20 to 3.17 | 5.84 to 5.80 | 12.1 to 12.2 | 188 to 141 |
| Highlighter, 500 elements | 532,000 to 1,146 | 137,100 to 312 | 59,670 to 219 | 117 to 3.33 | 193 to 5.97 | 231 to 12.5 | 4,812 to 281 |
| Drawing a rectangle, 500 elements | 4,185 to 1,158 | 1,156 to 391 | 672 to 188 | 4.91 to 3.63 | 8.19 to 6.35 | 9.25 to 7.15 | 812 to 297 |
| Moving, 500 elements | 7,703 to 3,537 | 2,062 to 656 | 1,500 to 938 | 9.94 to 9.55 | 16.2 to 12.2 | 22.4 to 12.9 | 1,328 to 422 |
| Resizing, 500 elements | 12,550 to 4,208 | 3,672 to 1,172 | 1,922 to 1,094 | 15.1 to 9.63 | 23.0 to 12.3 | 24.4 to 13.2 | 1,531 to 781 |
| Erasing, 500 elements | 9,429 to 2,907 | 2,391 to 734 | 1,266 to 469 | 98.6 to 4.16 | 187 to 7.10 | 222 to 8.72 | 2,406 to 500 |
| Laser | 4,846 to 4,847 | 953 to 844 | 1,516 to 1,766 | 4.87 to 4.31 | 8.38 to 7.21 | 11.8 to 9.41 | 1,672 to 1,047 |
| Eraser trail | 4,846 to 4,846 | 578 to 406 | 1,547 to 1,453 | 3.54 to 3.37 | 6.21 to 6.00 | 7.92 to 8.07 | 484 to 297 |
| Whiteboard pan, 500 elements | 9,025 to 7,177 | 2,375 to 1,781 | 2,438 to 2,250 | 19.7 to 18.8 | 25.6 to 25.2 | 36.5 to 27.7 | 953 to 781 |
| Following a window | 4,066 to 4,067 | 1,125 to 469 | 1,641 to 1,438 | 2.50 to 2.02 | 2.99 to 2.56 | 3.76 to 3.53 | 1,219 to 391 |

With the cap, laser, eraser trail and attached window run at the pace of the pointer, so their wall time is fixed.

### Commands, two cores

500 elements on the screen. With the cap, short commands often fit into one burst: undoing a clear took 52 ms in three runs and about 470 ms in the other two.

| Quantity | Before | After | With the cap, before | after |
|---|---|---|---|---|
| Undo, median (ms) | 2.29 | 0.54 | 2.29 | 0.54 |
| Undo, worst (ms) | 14.3 | 1.22 | 14.4 | 1.20 |
| Redo, median (ms) | 2.46 | 0.65 | 2.45 | 0.65 |
| Redo, worst (ms) | 16.5 | 1.62 | 16.7 | 1.64 |
| Clear (ms) | 4.50 | 4.15 | 4.47 | 4.30 |
| Undo of a clear (ms) | 158 | 52.0 | 570 | 52.4 |
| Undo, redo, clear: peak private bytes (MB) | 19.1 | 18.8 | 19.1 | 18.9 |
| Switch to the whiteboard (ms) | 19.0 | 19.5 | 20.4 | 18.9 |
| Drawing off and on (ms) | 186 | 82.1 | 616 | 81.6 |
| Mode switches: peak private bytes (MB) | 33.0 | 32.5 | 33.0 | 32.4 |
| PNG export (ms) | 456 | 103 | 1,563 | 103 |
| PNG export: peak private bytes (MB) | 89.3 | 38.4 | 89.3 | 38.4 |
| PNG export: written (MB) | 14.1 | 3.04 | 14.1 | 3.04 |
| Copy as image (ms) | 461 | 114 | 1,587 | 115 |
| Copy as image: peak private bytes (MB) | 89.3 | 49.6 | 89.3 | 49.6 |

### `measure.ps1`

`-IdleSeconds 30 -StartupRuns 15 -Cycles 500`, no limits. Idle processor time is 0 ms in every state, before and after.

| State (MB) | Working set | Private working set | Private bytes |
|---|---|---|---|
| Just started (hidden), +1.5 s | 0.38 to 0.38 | 0.12 to 0.12 | 2.45 to 2.46 |
| Hidden, toolbar handle only | 0.38 to 0.38 | 0.12 to 0.12 | 2.45 to 2.46 |
| Drawing, empty desktop | 29.93 to 29.98 | 14.75 to 14.79 | 16.61 to 16.62 |
| Drawing, 2 strokes | 31.92 to 31.96 | 15.02 to 15.06 | 16.66 to 16.67 |
| Drawing, after laser faded | 0.8 to 0.38 | 0.28 to 0.13 | 17.06 to 17.02 |
| Laser active (button held, trail alive) | 3.48 to 3.52 | 1.3 to 1.33 | 17 to 16.96 |
| Passthrough with annotations | 0.2 to 0.21 | 0.09 to 0.1 | 2.61 to 2.57 |
| Whiteboard, empty | 17.91 to 17.94 | 15.44 to 15.47 | 17.05 to 16.98 |
| Whiteboard, 1 stroke | 18.97 to 18.97 | 15.64 to 15.65 | 17.11 to 17.07 |
| Whiteboard, drawing off (overlay destroyed) | 0.2 to 0.2 | 0.09 to 0.09 | 2.61 to 2.57 |
| Desktop, drawing off, empty scene | 1.15 to 1.17 | 0.44 to 0.45 | 2.45 to 2.51 |
| Drawing, empty (baseline for strokes) | 29.83 to 29.86 | 14.69 to 14.71 | 16.7 to 16.72 |
| Drawing after 200 strokes | 31.9 to 31.93 | 15.03 to 15.04 | 16.64 to 16.66 |
| Passthrough with 200 strokes | 0.18 to 0.18 | 0.07 to 0.07 | 2.39 to 2.41 |
| After 200 undos | 31.12 to 31.15 | 14.92 to 14.94 | 16.64 to 16.66 |
| After clear | 31.42 to 31.45 | 14.98 to 15.01 | 16.64 to 16.66 |
| Leak: baseline (warm, empty) | 32.58 to 32.62 | 15.1 to 15.14 | 16.74 to 16.76 |
| Leak: after 500 cycles + clear | 33.89 to 33.95 | 15.32 to 15.34 | 16.66 to 16.67 |

| Quantity | Before | After |
|---|---|---|
| Start to first visible window, three alternating series of 15 | 62.6, 62.5, 62.9 ms | 62.5, 62.4, 62.9 ms |
| Executable | 184,320 bytes | 193,024 bytes |
| Long stroke of 2000 moves, CPU | 296.9 ms | 140.6 ms |
| Long stroke of 2000 moves, million cycles | 930 | 717 |
| 500 leak cycles, private bytes | -0.08 MB | -0.09 MB |

The keyboard step of the emergency exit is only valid when no window with administrator rights is in front, because Windows drops simulated keys for it. With an ordinary window in front it passed five times out of five in both builds.

### What each change contributed

Two cores, medians of five alternating runs against the previous step.

| Change | Note | Effect |
|---|---|---|
| Skip covered pixels, reject far elements early, blend only the visible part of a text | 0101 | With the rows below, erasing among 500 elements 100 to 5.7 ms median latency |
| Clear and redraw only the end of translucent strokes | 0102 | Translucent stroke 7872 to 610, highlighter 11350 to 1027 thousand cycles per event |
| Repaint only the end when such a stroke is finished | 0102 | Release over 500 elements 49.3 to 0.61 ms |
| Ink bounds instead of generous bounds | 0102 | Opaque stroke 5737 to 1384 dirty pixels per event |
| Dirty region in parts | 0102 | Erasing 5920 to 5433 thousand cycles, p95 9.2 to 8.3 ms |
| Trails in short pieces (three steps) | 0102 | Laser 4025 to about 3400, erasing 5395 to 3397, eraser trail 1313 to 1227 thousand cycles |
| Keep rendered texts between repaints | | Erasing 6688 to 5875, moving 2787 to 2524 thousand cycles, at most 0.2 MB more |
| Compress exports row by row | 0103 | Export 418 to 182 ms, peak 88.7 to 38.4 MB, file 14.1 to 3.0 MB |
| Filter, checksums and codes of the PNG encoder | 0103 | Export 125 to 99.5 ms |
| Follow a window without presenting, no redraw, one batch | 0104 | 10040 to 3009 thousand cycles per move |
| Toolbar before the other panels | | First window 43.3 to 35.4 ms after creation of the process in a patched build; not visible in `measure.ps1` |

### Tried and rejected

| Idea | Measured |
|---|---|
| Blend groups at the end of a row with SSE2 | at most 2 percent |
| `-O2` for `raster`, `render`, `pen`, `hatch` | at most 2 to 4 percent, 1.5 to 8 KB larger |
| Skip texts outside of the repainted area | no difference |
| Delay loading `shell32`, `advapi32`, `wtsapi32`, `imm32` | startup 44.0 to 43.6 ms (noise), 20 KB larger |
| Pan: write only changed pixels | no difference |
| Pan: copy past the cache | median 6 percent better, p95 9 and worst 18 percent worse |
| Pan: prefetch | 6187 to 6445 thousand cycles, worse |
| Trails: one present for each part | 3535 to 3631 thousand cycles, latency 4.33 to 4.57 ms, `dwm.exe` 4 percent more |
| Trails: pieces of three points, 64 parts | 3379 to 3593 thousand cycles, worse |
| Moves with `SWP_NOSENDCHANGING` | 6806 to 8285 thousand cycles, worse |
| Moves with `SWP_NOCOPYBITS`, `SWP_NOOWNERZORDER` | no difference |
| Rasterizer: early exit for groups without coverage, other pixel positions, branch hint | no difference, three attempts |
| Finished, undone and redone opaque strokes in pieces | release over 500 elements 35.3 to 35.7 ms, clearing 4.2 to 5.6 ms, worse |

### What is left

Shares of the processor time of PenPane in the final profile, above 5 percent:

| Contributor | Where | Why it stays |
|---|---|---|
| `UpdateLayeredWindowIndirect` (kernel) | 93 percent of an opaque stroke, 87 translucent, 55 highlighter and laser, 64 eraser, 49 pan, 10 to 41 with 500 elements | One call per event with the smallest rectangle; several calls were slower |
| `DeferWindowPos` (kernel) | 87 percent of following a window | One batch with the fewest windows |
| `rasterize_run`, `mask_add_capsule`, `polygon_crossings`, blending | 5 to 26 percent with 500 elements | Vectorized; three further attempts without gain |
| Clearing (`fill_row`) | 21 percent laser, 13 eraser | Limited to the pieces of the trail |
| Copy of the picture | 36 percent of the pan | Memory bandwidth; three attempts failed. A larger surface would avoid it and cost memory |
| Waiting for the compositor | move, resize, pan | Pacing on purpose |

### Not reached and not verified

- The executable is 8.7 KB larger (vectorized loops and compression). It got faster, not smaller.
- Memory while drawing is unchanged: it is the surface of the screen.
- Panning gained only 14 percent.
- `measure.ps1` sees no faster start: 62.5 ms before and after. Only the probe inside a patched build shows the toolbar about 8 ms earlier.
- Letting go of an opaque stroke over 500 elements still takes about 35 ms on this PC (107 before); the eraser 28 ms (92 before).
- Not tested: a real Celeron, throttling from heat, real pen or touch hardware, 4 GB of memory under pressure, slow storage, an integrated graphics chip, other refresh rates and several displays.

## First optimization pass

CPU and memory of the real `build\PenPane.exe`, before and after the optimization pass. Screen 2560x1376 at 100 percent, one display, Windows 11, release build. Every number comes from `scripts\measure.ps1` unless a row says otherwise.

### Method

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\measure.ps1 -IdleSeconds 60
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\measure.ps1 -Only startup -StartupRuns 15
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\measure.ps1 -Only leak -Cycles 500
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\measure.ps1 -Exe path\to\other\PenPane.exe -Json result.json
```

The script copies the executable into a scratch directory with a `penpane.ini` that sets `tool_lock = true` and binds `F22` to `clear`, so every run starts from the same configuration. It drives the program only through its public surface: a second launch toggles drawing, `SetCursorPos` and `mouse_event` draw strokes, `keybd_event` sends `Ctrl+Z`, `F22`, a double `F14` (whiteboard), `K` and `P` (laser and pen) and finally `Ctrl+Alt+Shift+Esc`. A WinForms window under the overlay counts the clicks that reach it, once with drawing off (must be 1) and once with drawing on (must be 0).

Per state the script waits for a settle time (8 s, longer than the 1.2 s auto-hide delay, so the one-shot timers have fired), reads memory with `GetProcessMemoryInfo` (`PROCESS_MEMORY_COUNTERS_EX2`: working set, private working set, private bytes), then holds still for `-IdleSeconds` and reports deltas of:

- `TotalProcessorTime`,
- `QueryProcessCycleTime` (sees bursts far below the time accounting resolution),
- context switches summed per thread from `Win32_PerfRawData_PerfProc_Thread`,
- thread count.

Other checks that are not in the script and were done by hand:

- Thread states and start addresses with `Get-Process ... .Threads`, per-thread processor time every 250 ms (`timeline` experiment, see note 0069).
- Working set composition per memory region with `VirtualQueryEx` and `QueryWorkingSetEx` (module, mapped or private, shared or not).
- Latency: a throwaway copy of `src` was patched with `QueryPerformanceCounter` around the pointer handler, around `overlay_present`, around `app_apply_state`, `render_everything` and `app_run`, built with the same flags as the release build and driven by a stroke script; results were written to a file at exit. The patch is not part of the repository.
- Rasterizer: a throwaway benchmark linking `canvas`, `raster`, `render`, `pen` and friends renders 3000 incremental pen events, a 3000-point stroke, 200 strokes, a full-screen ellipse and a full-screen filled rectangle on a 2560x1376 canvas. Output equality: `tests\render_preview.c` through `scripts\preview.ps1` (byte for byte, all seven images) and a comparison of 4000 random shapes against the previous rasterizer (0 differing pixels).

### Before and after

Idle CPU is 0 ms over 60 s in every state, before and after. Memory per state (MB):

| State | WS before | WS after | Private WS before | Private WS after | Private bytes before | Private bytes after |
|---|---|---|---|---|---|---|
| Just started, hidden, +1.5 s | 10.04 | 0.33 | 1.15 | 0.11 | 1.61 | 1.58 |
| Hidden, toolbar handle only | 10.04 | 0.34 | 1.15 | 0.11 | 1.61 | 1.58 |
| Drawing, empty desktop | 29.43 | 15.35 | 15.18 | 14.01 | 15.78 | 15.19 |
| Drawing, 2 strokes | 29.46 | 17.44 | 15.20 | 14.32 | 15.78 | 15.33 |
| Drawing, after laser faded | 29.68 | 0.89 | 15.20 | 0.30 | 15.77 | 15.33 |
| Laser active, trail alive | 29.90 | 3.19 | 15.18 | 1.00 | 15.75 | 15.43 |
| Passthrough with 2 strokes | 43.59 | 0.20 | 15.20 | 0.09 | 15.81 | 2.35 |
| Whiteboard, empty | 29.94 | 15.93 | 15.24 | 14.25 | 15.84 | 15.39 |
| Whiteboard, 1 stroke | 29.99 | 16.02 | 15.30 | 14.31 | 15.88 | 15.35 |
| Whiteboard, drawing off | 16.40 | 0.19 | 1.71 | 0.07 | 2.24 | 1.75 |
| Desktop, drawing off, empty | 16.70 | 0.20 | 1.71 | 0.09 | 2.23 | 1.72 |
| Drawing, empty (second run) | 30.41 | 16.18 | 15.70 | 14.43 | 16.31 | 15.75 |
| Drawing after 200 strokes | 30.97 | 17.77 | 16.71 | 14.66 | 17.29 | 15.68 |
| Passthrough with 200 strokes | 44.38 | 0.18 | 16.64 | 0.07 | 17.22 | 12.01 |
| After 200 undos | 30.45 | 16.49 | 15.93 | 14.50 | 16.52 | 15.69 |
| After clear | 30.29 | 16.65 | 15.77 | 14.44 | 16.41 | 15.65 |

In the drawing rows the surface (13.8 MB) is the private working set; it is not trimmed while the user draws. "Passthrough with 200 strokes" is the worst case for the compact surface: the random strokes cover almost the whole screen, so the surface is 12 MB; its working set is low only because the idle trim ran.

Other quantities:

| Quantity | Before | After |
|---|---|---|
| Executable size | 105,472 bytes | 99,328 bytes |
| Process start to first visible window (median of 15) | 63.5 ms | 47.5 ms |
| Loaded modules, hidden / drawing | 26 / 38 | 25 / 25 |
| Pointer event, handler to present return (average of about 620 events) | 0.257 ms | 0.245 ms |
| Of which `UpdateLayeredWindowIndirect` | 0.200 ms | 0.200 ms |
| Worst pointer event | 1.5 ms | 1.3 ms |
| Show drawing from hidden (create window and surface, render, present) | 79.6 ms | 52.5 ms |
| Show drawing from passthrough | 41.2 ms | 60.0 ms |
| Drawing off to passthrough | 27.0 ms | 23.6 ms |
| Switch to whiteboard from drawing | 11.5 ms | 10.8 ms |
| Show whiteboard from hidden | 56.6 ms | 53.1 ms |
| Processor time of a 2000-move stroke (about 32 s of wall time) | 31.2 ms | 31.3 ms |
| Draw, undo and clear, 500 balanced cycles: private bytes after warm-up, then at cycle 500 | 17.6, then 17.2 | 15.4, then 16.2 |

Notes on these rows:

- The long stroke costs about 15 microseconds of processor time per move, nearly all of it in the kernel and in the present call, so the faster rasterizer does not change it. A pen event spends roughly 0.2 ms in `UpdateLayeredWindowIndirect` and 0.025 ms in the rasterizer.
- Showing drawing from passthrough is slower than before because the compact surface has to be replaced by a full one (note 0060). Showing it from hidden is faster, mostly because text services no longer load (note 0062).
- The leak cycle is draw, draw, clear, undo, undo, undo, so history is balanced and the redo stack is dropped by the next stroke. Private bytes rise during the first 100 cycles (heap and mask buffers reaching their high-water mark) and stay flat afterwards in both builds; nothing grows with the number of cycles. Unbalanced work (strokes kept in the undo history) grows by design: unlimited undo is stored as element copies, about 5 KB per stroke.
- Cycles in the idle windows: every row reads 0 ms of processor time. The cycle counter shows 0.3 to 6 million cycles (0.1 to 2 ms) in some 60 s windows of both builds; they come with a change of the thread count (loader worker threads retiring or being created by Windows) and also occur in an empty 65 KB message-loop program (a 1.8 million cycle burst after 30 s). See note 0069.

### What each change contributed

| Change | Note | Effect |
|---|---|---|
| Passthrough surface covers the annotation extent | 0060 | Passthrough private bytes 15.8 to 2.4 MB, working set 43.6 to 0.2 MB (with 2 strokes); 17.2 to 12.0 MB for 200 strokes spread over the screen |
| Idle working set and scratch trim | 0061 | Hidden working set 10.0 to 0.3 MB; drawing off 16.4 to 0.2 MB; drawing after the laser 29.7 to 0.9 MB |
| Text services off for plain layouts | 0062 | Drawing working set 29.4 to 15.4 MB, modules 38 to 25, private bytes 15.8 to 15.2 MB |
| Per-file optimization levels | 0063 | Executable 105.5 to 99.3 KB |
| Rasterizer spans, specialization, blend fast paths | 0064 | Full-screen ellipse 19.6 to 5.3 ms, rectangle with fill 15.1 to 7.9 ms, 200-stroke repaint 67 to 51 ms, identical pixels |
| Tray icon after the toolbar handle | 0065 | Start to visible window 63.5 to 47.5 ms |

### Tried and rejected

| Idea | Measured | Note |
|---|---|---|
| `-nostartfiles` without the C runtime startup | 108.5 to 102.9 KB, private bytes 1.60 versus 1.62 MB, same 38 modules | 0066 |
| Remove `wtsapi32` | 4 fewer modules, 0.14 MB less private bytes, session unlock not verifiable | 0067 |
| `ImmAssociateContext` on the overlay, `ImmDisableTextFrameService` | 36 and 39 modules, no gain | 0062 |
| `-fno-unwind-tables` | 5.6 KB smaller, but the crash filter stops running | 0063 |
| `-Oz` everywhere | 97.3 KB, but a full-screen ellipse 39 ms before the span work | 0063 |
| `-O2` for the rasterizer, or everywhere | 102 KB, 120 KB | 0063 |
| Two-window drawing with a surface-free capture layer | about 13 MB less while drawing, not attempted for risk | 0068 |

## Remaining ideas

- Letting go of an opaque stroke repaints its whole rectangle, because its edges were blended step by step. Drawing it from the start into a mask of its own would leave only the end to repaint, as for translucent strokes, but would change the edges while drawing.
- A surface with a margin around the screen would let the whiteboard pan without copying the picture, for more memory.
- Export to the clipboard allocates a full-monitor canvas for the duration of the copy; with the canvas origin it could allocate only the annotation extent.
- Replace `wtsapi32` once unlock handling can be verified on a real session.
- A surface that is only as large as the strokes while drawing was tried after note 0068 and dropped because it stuttered.
