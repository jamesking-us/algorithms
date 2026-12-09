## The idea

Before a line is drawn, the part of it outside the window must be cut away. The window, in
lavender, is a rectangle `x_min ≤ x ≤ x_max`, `y_min ≤ y ≤ y_max`. Its four sides extended
split the plane into nine regions, and every point gets a four-bit **outcode** saying which
of the four lines it is beyond: top, bottom, right, left. A point inside the window has code
`0000`; a point above and to the left has `1001`. The table shows the codes of the two ends
of the segment being clipped, `P` and `Q`.

Two tests settle most segments at once:

- **Trivial accept.** Both codes are `0000`: both ends are inside, and since the window is
  convex, so is everything between them. Keep the segment, which turns green.
- **Trivial reject.** The codes share a `1` bit: both ends are beyond the same line, so the
  whole segment is. Drop it; it turns grey.

Otherwise, pick an end that is outside, and the first line its code says it is beyond. That
line is drawn in pink and the bit in the table is highlighted. Move the end to where the
segment crosses the line: the piece cut off turns grey, the end's code is recomputed, and
the two tests are tried again.

## Why it works

Moving an end to the crossing with a line it was beyond never removes any part of the
segment that is inside the window: everything cut off is on the far side of that line, and
the window is entirely on the near side. The end's new code no longer has that bit set,
since the point is now on the line. It may gain a bit, but only one the other end already
has, because the new end lies between the two old ones; and then the next test rejects. So
the bits set on the two ends only ever shrink, and the loop ends after at most four clips.
When it does, either both codes are zero (the rest is inside) or they share a bit (the rest
is outside).

The crossing itself is one division. For the top line `y = y_max`,
`x = x0 + (x1 − x0)·(y_max − y0) / (y1 − y0)`, and the denominator cannot be zero: one end
is above the line and the other, or the codes would share the top bit, is not.

## Cost

Computing an outcode is four comparisons, and both trivial tests are a single bitwise
operation. That is the point of the algorithm: in a scene where most segments are wholly
inside or wholly off to one side, nearly all of them are decided with no arithmetic at all.
Segments that need clipping take at most four rounds, each with one multiplication and one
division.

## Pitfalls

- **Not every miss is trivial.** A segment whose ends are in two corner regions, with no bit
  in common, can still miss the window. **Ends in corner regions: two misses and a hit**
  shows two: `P1` is clipped to the left line, lands above the window, and only then do
  the codes share the top bit. The third segment, with ends in similar regions, does hit
  the window after two clips.
- **Clipping the wrong end first** is not wrong, just slower: any end that is outside and
  any of its set bits will do. The order here is top, bottom, right, left, which matches the
  columns of the table.
- **Rounding.** After a clip, the new coordinate on the line is exact, but the other one is
  rounded. Recomputing the outcode from a rounded value can set a bit for a point a hair
  outside, which costs one more clip but never a wrong answer by more than the rounding.
  Comparisons that treat a point on the line as inside avoid needless clips.
- **Window edges inclusive or not.** A segment that only touches the window at a corner is
  kept here as a single point. Some renderers prefer to drop it.

## In practice

Cohen–Sutherland was designed for the first flight simulators in the 1960s, when most lines
of a scene were far off screen. Liang–Barsky and Cyrus–Beck clip in one pass using the
segment's parametric form, with fewer divisions, and generalise to convex windows. Graphics
hardware clips triangles in homogeneous coordinates against the view volume, which is the
same outcode idea with six planes instead of four lines.
