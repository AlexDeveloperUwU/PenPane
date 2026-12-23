# 0103. Exports are compressed and encoded row by row

- Status: accepted
- Date: 2026-12-23

## Problem

PNG files were written without compression: 14 MB for a full screen, with three copies of the image in memory while encoding. On a small computer with slow storage and 4 GB of memory that is the most expensive thing PenPane does.

## Decision

`png_encode` asks for one row at a time, applies the "up" filter and compresses with run-length matches of distance four and the fixed Huffman codes of deflate.

## Why

Drawings are mostly empty or flat, so repeated pixels are nearly all there is to gain. The encoder needs three rows of memory, no search window and no tables per file. The decoded pixels are identical.

## Alternatives rejected

- Full deflate with a search window: better for photographs behind the drawings, but several times slower and much more code.
- The image codecs of Windows (WIC): loads several libraries and COM for one function.

## Consequences

Files of drawings are several times smaller. A photograph behind the drawings compresses little, and in the worst case a file is about an eighth larger than without compression.
