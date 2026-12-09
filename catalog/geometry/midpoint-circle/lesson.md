## The idea

To draw a circle of radius `r` on a grid of pixels, light the pixel nearest to the circle in
every row and column it passes through. A circle is symmetric eight ways: if `(x, y)` is on
it, so are `(y, x)`, `(−x, y)`, `(x, −y)` and the other sign and swap combinations. So only
one eighth needs computing, and every pixel found there gives seven more for free.

The algorithm computes the eighth that starts at the rightmost point `(r, 0)` and climbs
until the circle reaches 45 degrees, where `x = y`. On screen, the pixel the arithmetic
chose turns orange and shows the decision variable `d`; its seven mirror images turn green
in the same step.

## Why it works

In that eighth the circle is steep: going up one row moves it left by less than one column.
So from the pixel `(x, y)`, the next pixel is either `(x, y + 1)` or `(x − 1, y + 1)`. The
algorithm looks at the point halfway between them, `(x − 1/2, y + 1)`, and asks whether it
is inside the circle. If it is, the circle passes to its right and `x` is the nearer
column; if not, `x − 1` is.

Inside means `(x − 1/2)² + (y + 1)² < r²`. Multiplying out and dropping a constant quarter,
which cannot change the sign of a whole number, gives the integer

`d = x(x − 1) + (y + 1)² − r²`,

negative exactly when the midpoint is inside. It starts at `1 − r` for `(r, 0)`. Moving up a
row adds `2y + 1` to it; moving left as well adds a further `−2x`. Both are additions of
small integers, so the loop has no multiplication and no square root, and the result is the
same as rounding `√(r² − y²)` to the nearest integer in every row.

**A circle of radius 7** takes six steps: `d` goes `−6, −3, 2, −3, 6, 7`, and the two
positive values are the two times the circle moves one column in. Six steps light 40 pixels.

## Cost

About `r / √2` steps, each a few additions, light about `4√2·r ≈ 5.7r` pixels: the work per
pixel is constant. Without the symmetry, a direct approach would compute a square root per
column and still need to treat the steep parts separately to avoid gaps.

## Pitfalls

- **Pixels lit twice.** Where the eighths meet, at `y = 0` and at `x = y`, two mirror
  images land on the same pixel. That is harmless for an opaque colour but wrong for
  blending or XOR drawing. Small circles are where this happens most: in **Radii 1 to 5
  around one centre** the radius-1 circle is just four pixels in a plus sign.
- **Concentric circles leave gaps.** The same input draws five rings, one pixel apart, and
  they do not fill the disc: dark pixels remain between rings, mostly near the diagonals,
  where a ring steps both left and up at once. Filling a disc needs a fill, not circles of
  every radius.
- **Clipping.** A circle can be partly off the screen. **A circle partly off the screen**
  computes every pixel and lights only those that land on the grid. A real renderer would
  instead skip whole eighths that are entirely outside.
- **Starting value.** Textbooks often start with `5/4 − r`, the exact midpoint test. Using
  `1 − r` is the same test, since `d` is always an integer and the quarter cannot change its
  sign; mixing the two in one program, or using floating point, is a common source of
  off-by-one bumps.
- **Ellipses are not symmetric eight ways.** They have only four-way symmetry, and the
  region where `x` steps must be found separately from the region where `y` does.

## In practice

The midpoint circle algorithm, also called Bresenham's circle algorithm, is how plotters and
early graphics hardware drew circles, and it is still used for pixel-exact circles in
embedded displays and pixel-art tools. The midpoint test generalises to any curve given as
`f(x, y) = 0`: evaluate `f` at the midpoint between the two candidate pixels and update it
incrementally.
