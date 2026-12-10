## The idea

Bresenham's algorithm draws a line by lighting exactly one pixel in each column: the one
nearest to the true line. Every pixel is either fully on or fully off, so a gentle slope
comes out as a staircase with visible steps, the "jaggies".

Xiaolin Wu's line lights **two** pixels in each column instead: the one just below the true
line and the one just above it. It shares one unit of ink between them in proportion to how
near the line passes to each. A line passing exactly through a pixel's centre lights it
fully; a line passing halfway between two pixels lights both at one half. Seen from a
distance, the eye averages the two and sees a smooth line in between.

The table **anti-aliased** holds the brightness of each pixel, from 0 (blank) to 1 (fully
inked). Pixels at one half or more turn green, fainter ones blue. The table **one pixel per
column** draws the same line Bresenham's way, for comparison. The variable `gradient` is the
slope of the line, and `y` is the exact height of the line in the current column. The whole
number below `y` picks the lower pixel, and the fraction above it is the share of the upper
one.

## Why it works

Walking along `x`, the true line rises by `gradient` per column, so its height in column `x`
is `y0 + gradient·(x − x0)`. Write that height as `below + fraction`. The line is `fraction`
of a pixel above the centre of pixel `below`, and `1 − fraction` below the centre of pixel
`below + 1`. Giving each pixel ink equal to one minus its distance from the line means
`1 − fraction` for the lower pixel and `fraction` for the upper one. The two always add up to
one, so the line looks equally heavy everywhere along its length.

A steep line, which climbs more than one row per column, would leave gaps if drawn by
columns. As in Bresenham's algorithm, it is drawn with `x` and `y` swapped: by rows, two
pixels per row.

Where two lines cross, the new ink covers the share of the pixel that is still blank:
`old + coverage − old·coverage`. A pixel can never be brighter than 1, and the order in which
the lines are drawn does not matter.

## Cost

Each column costs a constant amount of work: one height, two pixels. A line spanning `n`
columns takes `O(n)` time and lights at most `2n` pixels. No memory is needed beyond the image.

**A gentle slope, against Bresenham's** draws a line from (1, 1) to (14, 6). The table one
pixel per column shows the staircase; the anti-aliased table shows each step blended into
the next. **Steep: two pixels per row** climbs eleven rows over six columns and is drawn by
rows. **Nearly flat: the brightness slides between rows** rises two rows over fifteen
columns, so the ink slides slowly from one row to the next, where Bresenham's line jumps
twice, a whole row at a time. **Two lines cross; a diagonal needs no blending** draws a diagonal whose height is a
whole number in every column: the upper pixel's share is zero, and the line is as sharp as
Bresenham's. Where the two lines cross, their ink adds up.

## Pitfalls

- **Brightness is not lightness.** Screens and eyes respond to brightness non-linearly. A
  pixel at one half does not look half as bright unless the value is gamma-corrected first.
- **The ends.** Wu's original algorithm treats the first and last pixels separately, sharing
  ink by how far the endpoints lie from pixel centres. With whole-number endpoints, as here,
  both ends land exactly on a pixel.
- **Floating point.** Computing `y` by adding `gradient` again and again lets rounding
  accumulate; here each height is computed from scratch. Wu's own version uses fixed-point
  arithmetic, with the fraction in the low bits of an integer.
- **Overdraw.** Simply adding the ink of two crossing lines could exceed 1. Blending as
  above, or taking the maximum, keeps it in range.
- **Background colour.** The brightness is a mixing weight between the line colour and
  whatever is behind. On a coloured background the blend must use that colour, not black.

## In practice

Wu's line is the classic fast anti-aliased line. Font rendering and vector graphics
libraries use the more general idea behind it: compute how much of each pixel a shape covers,
and use that as its opacity. Graphics hardware does the same with multisampling, testing
several points per pixel instead of one, and averaging the results.
