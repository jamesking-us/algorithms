## The idea

A screen is a grid of pixels, and a straight line between two pixel centres passes between
most of them. Drawing it means choosing, for every column the line crosses, the one pixel
nearest to it (or, for a steep line, one pixel in every row). The grid on screen is that
screen: row labels are `y`, growing upward, and column labels are `x`. The end point is
marked before drawing starts.

Bresenham's algorithm walks along the axis the line covers more of, the **major axis**, one
pixel per step. Along the other axis, the **minor axis**, it moves at most one pixel per
step, and only when the true line has drifted more than half a pixel away from the row (or
column) it is drawing in. It keeps track of that drift in one integer, `error`, and uses
nothing but additions, subtractions and comparisons with zero.

Each lit pixel turns green and shows the value `error` had when it was drawn. A positive
value means the next pixel steps along the minor axis as well; zero or negative means it
does not.

## Why it works

Take a gentle line going right and up, `dx` columns wide and `dy` rows tall with `dx ≥ dy`.
The true line rises `dy / dx` per column. After drawing a pixel, the question is whether the
line, one column further on, is above or below the midpoint between the two candidate rows.
Call the line's height above the current row at the next column `h`; step up when
`h > 1/2`.

`h` changes by `dy / dx` every column, and by `−1` whenever the algorithm steps up. Multiply
`h − 1/2` by `2·dx` and every quantity becomes an integer:

- start: `error = 2·dy − dx`;
- every step: `error += 2·dy`;
- every step up: `error −= 2·dx`.

So `error > 0` exactly when `h > 1/2`: the pixel chosen in each column is the nearest one, and
the arithmetic is exact. In **A gentle slope** (13 columns, 5 rows) the values written into
the pixels go `−3, 7, −9, 1, −15, …`: each positive value is followed by a step up.

The other seven octants are the same algorithm with the roles of `x` and `y` exchanged when
the line is steep (`major axis = y`), and with the steps along each axis negative when the
line runs left or down. The variables panel shows both choices for each line. **Steep, drawn
down and to the left** has `major axis = y` and `step = (-1, -1)`; **One line into each of
the eight octants** draws eight lines out from one centre pixel, which turns orange
(`Lit again`) as every line passes through it.

## Cost

One step per pixel along the major axis: `max(|dx|, |dy|) + 1` pixels, each costing a
comparison and two or three integer additions. No multiplication or division appears inside
the loop, which is why the algorithm was a natural fit for 1960s plotters and is still what
hardware rasterisers and line-drawing routines do.

## Pitfalls

- **Ties.** When the line passes exactly halfway between two pixels, `error` is zero and
  either choice is equally near. This implementation does not step on a tie, so the choice
  depends on which end the line is drawn from. **The same line drawn both ways** draws from
  (1, 1) to (9, 3) and back: at `x = 3` and `x = 7` the two passes light different pixels,
  shown green, while the pixels they share turn orange. Renderers that must draw a line
  identically in both directions sort its end points first.
- **Off-by-one at the ends.** The loop runs `major + 1` times so that both end points are
  lit. Polygon renderers often leave out the last pixel so that two lines meeting at a corner
  do not light it twice.
- **Using floating point instead.** Adding a real slope every step works, but rounding
  errors accumulate along long lines, and the result can differ between machines.
- **Gaps in steep lines.** Stepping along `x` for a line steeper than 45 degrees skips rows.
  Choosing the major axis by comparing `|dx|` with `|dy|` is what prevents it.

## In practice

The same error-term idea draws circles and ellipses (the midpoint circle algorithm), and
walks a ray through a voxel grid in games and ray tracers. Graphics cards draw lines with
the same decision rule, plus anti-aliasing, which shades the two candidate pixels in
proportion to how near the line passes instead of choosing one.
