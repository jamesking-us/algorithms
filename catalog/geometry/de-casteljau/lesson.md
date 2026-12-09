## The idea

A Bézier curve is defined by a few **control points**, `P0` to `Pn`, joined on screen by the
blue control polygon. The curve starts at `P0`, ends at `Pn`, and is pulled toward the
points in between without, in general, passing through them. De Casteljau's algorithm finds
the point of the curve for a parameter `t` between 0 and 1 using nothing but one operation:
the point a fraction `t` of the way from one point to another, `(1 − t)·A + t·B`.

Apply it to every pair of neighbouring control points: `n + 1` points give `n` new ones,
`Q0, Q1, …`, joined by a yellow line. Apply it again to those: `R0, R1, …`, in orange. Each
level has one point fewer, and the last level is a single point, the diamond `B`. That is
the curve's point at `t`. The green curve grows by one point for each value of `t`, here
`t = 0, 1/steps, 2/steps, …, 1`, and the construction is cleared away before the next.

## Why it works

For two control points the construction is the straight segment `(1 − t)·P0 + t·P1`, the
Bézier curve of degree 1. For three, the two level-1 points move along the two sides of the
control polygon, and `B` moves along the line between them; expanding the arithmetic gives

`B(t) = (1 − t)²·P0 + 2t(1 − t)·P1 + t²·P2`.

In general each control point `Pi` ends up weighted by the Bernstein polynomial
`C(n, i)·tⁱ·(1 − t)ⁿ⁻ⁱ`: the number of ways to reach `B` from `Pi` through the levels, going
right with weight `t` and left with weight `1 − t`. These weights are never negative and
always add up to 1, which explains the curve's main properties:

- it starts at `P0` (`t = 0`) and ends at `Pn` (`t = 1`), in the direction of the first and
  last sides of the control polygon;
- it stays inside the convex hull of the control points, since every point of it is an
  average of them.

The line through the last two points before `B` is also the curve's tangent at `B`. Watch
it in **Cubic: an S-curve**: the orange line between `R0` and `R1` touches the curve at `B`.

## Cost

One point of a curve of degree `n` takes `n + (n − 1) + … + 1 = n(n + 1)/2` interpolations,
each two multiplications and an addition per coordinate: `O(n²)`. Evaluating the Bernstein
form directly is `O(n)` per point with precomputed binomials, but de Casteljau's version
uses only convex combinations of nearby points and is far better behaved numerically. For
drawing, the degree is almost always 2 or 3, so the difference does not matter.

## Pitfalls

- **Too few samples.** The curve on screen is a polyline through the sampled points, and
  **Cubic with a loop** needs many to look smooth where it bends sharply. Renderers choose
  the number of steps from the size of the control polygon, or subdivide until each piece is
  flat enough.
- **The curve does not go through the middle control points.** Designers who expect it to
  are surprised; a curve through given points needs a different construction, such as a
  Catmull–Rom spline.
- **High degree.** **Quartic: five control points** shows that moving one control point
  pulls on the whole curve. Long shapes are built from many cubic pieces joined end to end
  instead of one curve of high degree.
- **Equal steps in `t` are not equal steps along the curve.** The samples bunch up where
  the control points are close together and spread out where they are far apart.

## In practice

Cubic Bézier curves are the paths of PostScript, PDF, SVG and every vector drawing program,
and quadratic ones describe the outlines of TrueType fonts. The construction also splits a
curve in two: the points on the left edge of the triangle of levels (`P0, Q0, R0, …, B`) are
the control points of the first half, and those on the right edge of the second. Repeated
splitting until each piece is nearly straight is how renderers flatten curves into line
segments, and how curves are intersected with lines and with each other.
