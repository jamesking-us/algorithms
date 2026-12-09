## The idea

Jarvis march finds the convex hull the way a parcel is wrapped: hold a string at one
corner, swing it around the points until it touches one, and continue from there. It is
also called gift wrapping.

The start is the leftmost point, and the lowest of those if several are equally far left.
It is certainly a corner, and it turns green.

From the current corner, the orange **candidate edge** points at some other point. Every
remaining point is tested against it. The player links the candidate to the point being
tested. If that point lies to the right of the candidate edge, the edge swings to it. If
it lies straight ahead and farther away, the edge also moves to it. After all points have
been tested, nothing lies to the right of the edge. It becomes part of the green hull, and
its far end is the next corner.

The march stops when the next corner is the start again. `turn tests` counts the tests so
far, and `corners` the corners at the end.

## Why it works

Take a line through two of the points. If every other point is on one side of it or on it,
the segment between the two is an edge of the hull. The pass from a corner finds exactly
such a line: when it ends, no point is to the right of the candidate edge.

Finding it is the same as finding a maximum. From a corner of the hull, all the other
points lie within half a turn of each other, so "is to the right of" orders them
consistently, and one pass that keeps the best seen so far ends with the rightmost.

Each pass yields the next corner counter-clockwise. The hull has finitely many corners and
the start is one of them, so the march comes back to it.

The test is the sign of a cross product, the same one Graham scan uses. No angle is
computed.

## Cost

Each corner costs one pass over the points. With `n` points and `h` corners that is
`O(n · h)` tests: here exactly `h · (n − 2)`, since a pass skips the corner itself and its
first candidate.

**Three corners: three passes over the points** has 13 points and finishes in 33 tests.
**Every point is a corner: the worst case** has 12 points and needs 120. One point fewer,
and almost four times the work.

Graham scan takes `O(n log n)` whatever the hull looks like: after sorting, 21 tests on
the first of those inputs and 10 on the second. So Jarvis march wins only when `h` is
smaller than about `log n`. That happens: for points scattered evenly in a square the
expected number of corners grows like `log n`. For points scattered in a disc it grows
like the cube root of `n`, and for points on a circle it is `n`, which makes the march
quadratic.

Apart from the hull itself, the march needs no memory.

## Pitfalls

- **Points on one line.** Among points straight ahead the edge must go to the farthest. In
  **Points in rows: collinear runs** the first edge reaches C, then jumps past it to F, and
  K between them is never chosen. Taking the nearest instead adds points that are not
  corners, and with a careless test the march can stall.
- **A start that is not a corner.** The leftmost point is safe only with a rule for ties.
  The middle one of three points with the same `x` is not a corner.
- **Duplicate points.** Two copies of the start make "back at the start" ambiguous. Remove
  duplicates first.
- **Floating-point coordinates.** If rounding makes the turn tests contradict each other,
  the march may never return to the start. Use exact arithmetic, or stop after `n` corners
  at the latest.

## In practice

Jarvis march is the choice when the hull is known to be small, and it is the easiest hull
algorithm to carry over to three dimensions, where the string becomes a sheet of paper
folded around an edge. It is **output-sensitive**: its cost depends on the size of the
answer and not only of the input.

Chan's algorithm combines the two approaches. It splits the points into small groups,
builds each group's hull with Graham scan, and then wraps those hulls with a Jarvis march.
The result takes `O(n log h)`, which is never worse than either.
