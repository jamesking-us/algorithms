## The idea

To fill a polygon on a screen, decide for every pixel whether its centre is inside. Testing
each pixel against every edge would work but wastes effort: along one row of pixels, the
answer only changes where an edge crosses the row. Sorted by `x`, those crossings pair up.
Between the first and second the row is inside, between the second and third outside,
between the third and fourth inside again, and so on. That is the even-odd rule, and the
scanline algorithm fills whole runs of pixels, **spans**, between consecutive pairs.

The polygon's corners are lettered A, B, C, … in order and marked on the pixel grid in
lavender; edge `AB` runs from A to B. Two tables drive the sweep up the rows:

- The **edge table** files every edge under the lowest row it reaches. Horizontal edges are
  left out: the rows above and below them already stop at their ends.
- The **active edge list** holds the edges that cross the current row, with where each
  crosses (`x`), how far that moves per row (`dx/dy`) and the row where the edge ends
  (`y max`). The variables panel shows its order.

For each row `y`, edges filed under `y` move from the edge table to the active list. The list
is sorted by `x`, and the spans between pairs are filled green; the two edges bounding a
span are highlighted in the table while it is filled. Edges that end at the next row leave
(their row is cleared and greyed), and every other edge adds `dx/dy` to its `x`.

## Why it works

A pixel centre `(x, y)` is inside the polygon under the even-odd rule when a ray from it to
the left crosses the boundary an odd number of times. The edges crossing row `y` are exactly
the active ones, and the crossings to the left of `x` are the first few in sorted order. An
odd count means `x` lies between crossing `2k + 1` and crossing `2k + 2`: inside a span.

Two conventions keep every pixel counted once:

- An edge covers the rows from its lower end up to, but not including, its upper end. At a
  corner where one edge ends and the next begins, the row is crossed once, as it should be;
  at a peak or a valley, it is crossed twice or not at all, and the span there is empty or
  closed correctly.
- A span covers the pixels from `⌈x_left⌉` up to, but not including, `x_right`. A pixel whose
  centre is exactly on the left edge is filled; one exactly on the right edge is not. So two
  polygons sharing an edge never paint the same pixel twice, and none is left unpainted.

The crossings are kept exact. An edge from `(x_a, y_a)` up to `(x_b, y_b)` crosses row `y` at
`x_a + (y − y_a)·dx/dy`. The code stores the numerator `x_a·dy + (y − y_a)·dx` as an integer and
adds `dx` per row, so no rounding ever accumulates; `⌈x⌉` is an integer division.

## Cost

Take a polygon of `n` edges spanning `h` rows and filling `p` pixels. Building the edge table
is `O(n + h)`. Each row then costs the number of active edges to update and sort, plus the
pixels filled. Because the order of the active edges changes only where edges cross, the list
is nearly sorted from one row to the next and an insertion sort runs in close to linear time,
so the total is usually `O(n + h·n + p)`, and for simple shapes with two edges per row just
`O(n + h + p)`. Every inside pixel is written once: **A triangle** fills 30 pixels and **A
crown** 60.

## Pitfalls

- **Counting a corner twice.** If both edges meeting at a corner include the corner's row,
  a row through an ordinary corner gets two crossings there instead of one, and the span
  parity flips for the rest of the row. The half-open rule for edges is what prevents it.
- **Self-intersecting polygons.** **A five-pointed star** is drawn as one polygon whose edges
  cross. The active list changes order between rows (watch it go from `AB BC DE EA` to
  `AB DE BC EA` and then `DE AB EA BC`), which is why it is sorted every row rather than only
  when edges arrive.
  Under the even-odd rule the pentagon in the middle is crossed twice and stays empty. The
  nonzero winding rule, which counts edges going up as +1 and down as −1, would fill it.
- **Floating-point crossings.** Adding a rounded `dx/dy` row after row drifts, and a span
  can gain or lose a pixel at its end, or two neighbouring polygons can leave a crack.
- **Which pixels are inside.** Filling from the pixel nearest the left crossing to the pixel
  nearest the right one paints shared edges twice and makes polygons look a pixel too large.

## In practice

Scanline filling was how most 2-D graphics libraries and early 3-D hardware filled polygons,
and the same sweep with an active edge list underlies hidden-surface algorithms that keep a
depth per span. Modern GPUs test pixels against the three edges of a triangle in parallel
instead, with exactly these tie-breaking rules for pixels on an edge (the "top-left rule").
Font renderers and vector graphics libraries still use scanline sweeps, often with
fractional coverage per pixel for anti-aliasing.
