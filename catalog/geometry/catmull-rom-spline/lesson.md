## The idea

A Bézier curve is steered by control points but passes through only the first and last. A
**Catmull-Rom spline** passes through every one of its control points, which makes it the
natural choice when the points are positions a path must visit: keyframes of an animation,
waypoints of a camera, samples of a measured outline.

The curve is built one segment at a time, from `P[i]` to `P[i+1]`. Each segment is a cubic
fixed by four numbers per coordinate: where it starts and ends, and the direction and speed it
has at each end. The positions are the two control points, shown in orange. The directions
come from their neighbours, shown in yellow: in the simplest version, the tangent at `P[i]`
runs parallel to the line from `P[i-1]` to `P[i+1]`. The two pink handles show these tangents, each drawn at a third of
its length, which is where a Bézier curve would put its middle control points. `segment` names
the segment being drawn.

Because neighbouring segments use the same tangent at the point they share, the curve passes
through it smoothly, with no corner. The thin blue line is the **control polygon**, for
comparison. At the two ends there is no outer neighbour, so the curve invents one by
reflecting the second point through the first.

## Why it works

Each segment is a cubic Hermite curve: four blending functions mix the start, the end and the
two tangents, and for `s` from 0 to 1 the curve goes from `P[i]` to `P[i+1]` with exactly the
given slopes at both ends. Two segments that meet at a point with the same tangent there join
with a continuous direction.

The tangents carry one more choice: how far apart neighbouring points are counted to be. This
spacing is `|P[i+1] − P[i]|` raised to a power `alpha`, shown as `alpha`.

- **Uniform**, `alpha = 0`, counts every gap as 1. The tangent at `P[i]` is simply half the
  chord from `P[i-1]` to `P[i+1]`. It is the simplest, but when points are unevenly spaced,
  a long chord makes a long tangent on a short segment, and the curve overshoots or even loops.
- **Centripetal**, `alpha = 1/2`, counts gaps by the square root of their length. It can be
  proved never to form loops or cusps within a segment, and it hugs the control points.
- **Chordal**, `alpha = 1`, counts gaps by their length. It gives the roundest curves, which
  can swing wide at sharp turns.

Each curve gets its own colour, so that two or three of them can be compared over the same
control points.

## Cost

A segment needs only its four nearest control points: adding a point or moving one changes
at most four segments, and drawing `n` points with `k` samples per segment takes `O(n·k)`
time. No system of equations is solved, unlike for a natural cubic spline, whose every
segment depends on every point.

**Evenly spaced points: the uniform spline** has five points about equally far apart, where
all three choices of `alpha` give nearly the same curve, so only the uniform one is drawn.
**A close pair: uniform loops, centripetal does not** has two control points almost on top of
each other between two long gaps. The uniform tangents there are as long as the long chords,
and the curve makes a small loop between the pair; the centripetal curve passes through
cleanly. **Sharp turns: uniform, centripetal and chordal** draws all three through a zigzag,
from the tight uniform curve to the wide chordal one.

## Pitfalls

- **Loops and cusps.** The uniform spline is the one most often written, and the one that
  misbehaves on uneven spacing. Use centripetal when the spacing is not under your control.
- **Equal neighbouring points.** With `alpha > 0` a zero gap divides by zero. Remove repeated
  points, or count a zero gap as 1, as here.
- **The ends.** The first and last segments need a point beyond the end. Reflecting the second
  point, repeating the end point, or a closed loop that wraps round all give different ends.
- **Only the shape is smooth.** The parameter `s` does not run at constant speed along the
  curve. For motion at a steady pace, the curve must be reparametrised by arc length.
- **Not inside the control polygon.** Unlike a Bézier curve, the spline can leave the convex
  hull of its control points, as the uniform curve in **A close pair** does.

## In practice

Catmull-Rom splines are everywhere a path must go through given points: camera paths and
keyframe interpolation in animation and games, smooth outlines through digitised points,
and image resampling, where the Catmull-Rom cubic is a standard interpolation kernel. Since
each segment can be rewritten as a cubic Bézier curve, with the handles drawn here as its
middle control points, any Bézier renderer can draw them.
