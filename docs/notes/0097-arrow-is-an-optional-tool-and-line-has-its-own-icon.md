# 0097. Arrow is an optional tool and the line has its own icon

- Status: accepted
- Date: 2026-12-03

## Problem

Note 0095 merged line and arrow into one tool and kept the arrow icon on it. Users read the icon as "arrow only" and did not find the plain line. Some people also draw many arrows and want them one click away without changing the arrowhead option in the properties panel each time.

## Decision

The line tool shows a plain diagonal line. A separate `arrow` tool (shortcut `A`, action `tool_arrow`) draws the same line element with an end arrowhead and the arrow icon. It is hidden by default and can be shown in Settings > Toolbar. Selecting the arrow tool sets the arrowhead style to "end"; going from the arrow tool to the line tool sets it back to "none". The line tool still offers the Arrowheads row in the properties panel.

The names `arrow` and `tool_arrow` are real names again instead of aliases of the line tool.

## Why

It fixes the confusing icon without bringing back a second element type: both tools make `ELEMENT_LINE`, so there is nothing to keep in sync except the preset.

## Alternatives rejected

- Keep one tool and only change the icon: does not give the one-click arrow.
- Show the arrow button by default: the toolbar already has ten visible tools, and the number keys stop at ten.

## Consequences

Configuration files written by 0.8 list neither `arrow` nor `hand`, so the arrow button appears for them until `arrow` is added to `hidden_tools`. It partly supersedes note 0095.
