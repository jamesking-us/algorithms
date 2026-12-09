## The idea

The **convex hull** of a set of points is the smallest convex polygon that contains them
all. Quickhull finds it the way quicksort sorts: split the problem with a line, throw away
what cannot matter, and solve the two pieces that are left.

It starts from two points that are certainly corners: the leftmost and the rightmost. Both
turn green, and the orange hull so far is the segment between them. That segment cuts the
cloud in two: the points below it and the points above it. Each half is handed to `find`,
which appears on the call stack with the two ends of its line, `p` and `q`.

`find(p, q)` looks only at the points to the right of the pink **dividing line** from `p`
to `q`, the side away from the hull so far. It picks the point farthest from the line, and
the player links the farthest point so far to each point it is compared with. That point
is a corner: it turns green and joins the hull between `p` and `q`. The yellow triangle
from `p` through the new corner to `q` now covers part of the cloud, and every point inside
it turns grey: it can never be a corner. `discarded` counts them. The points still outside
lie beyond one of the triangle's two outer sides, and `find` is called again for each side.
A side with nothing beyond it is an edge of the hull, and that call returns at once.

When every call has returned, the hull turns green and `corners` counts its points.

## Why it works

The point farthest from a line, on one side of it, is a corner: the line parallel to the
dividing line through that point has every point on one side, so it supports the hull
there. If several points tie for farthest, they lie on that parallel line, and only the two
at its ends are corners. The code breaks a tie by taking the one nearest `p`, which is an
end.

A point inside the triangle `p`, far point, `q` is inside the hull, because all three
corners of the triangle are on the hull. A point beyond the side from `p` to the far point
can only be separated from the hull by corners between those two, so it is handed to that
call and to no other. Each call therefore finds exactly the corners between its `p` and
`q`, in order, and the two calls from the first line cover the whole hull.

Distances are never computed. For a fixed line from `p` to `q`, the cross product of
`q − p` and `r − p` is the distance of `r` from the line times the length of `pq`, so
comparing cross products compares distances. With whole-number coordinates every test is
exact.

## Cost

Each call looks at its points once to find the farthest, and once more to split them. How
much work that adds up to depends on how evenly the splits go, just as with quicksort.

**A triangle holds everything: most points go at once** is the best case: one call, 10
comparisons, and 10 of the 13 points are discarded by the first triangle. **A scattered
cloud** needs 13 comparisons in three calls, and nine points go grey along the way.
**Points on the lines** discards 10 of its 15 points with 10 comparisons.
**Every point is a corner: the deepest recursion** discards nothing. It makes ten calls,
one for each corner after the first two, but the 12 comparisons are still few because each
call has only a few points left to look at.

On random points quickhull takes `O(n log n)`, and much less when most points are inside
the first few triangles. The worst case is `O(n²)`: points on a circle placed so that each
split peels off only one corner, leaving all the rest on one side. The recursion depth is
at most the number of corners.

## Pitfalls

- **Ties for farthest.** In **Points on the lines: ties and collinear runs**, G, A, I and M
  lie on a line parallel to the first dividing line, all equally far from it. Only G and M,
  at the ends of that row, are corners. Picking A or I would add a point that is not a
  corner; taking the one nearest `p` picks G, and A and I go grey later, on the edge from G
  to M.
- **Points on a line.** "To the right" must be strict. A point exactly on a dividing line
  lies between two corners and is not one itself. In the same input C, N and K lie on the
  first line, from J to D, and are discarded before any call; F, on the bottom edge, goes
  with the first triangle.
- **Inserting in order.** Each new corner belongs between `p` and `q` in the hull. Building
  the list in the order calls finish, without that care, gives the corners in a scrambled
  order.
- **Deep recursion.** With many corners, as in **Every point is a corner**, the call stack
  grows with the size of the hull. Very large inputs need an explicit stack.

## In practice

Quickhull is the algorithm behind Qhull, the library used by MATLAB, SciPy, R and many
others, because the same idea works in three and more dimensions: the farthest point from a
face of the current hull is a new corner, and the points inside the new cone are thrown
away. On typical data most points disappear in the first few steps, so it is usually faster
than its worst case suggests.

For points in the plane, Andrew's monotone chain is simpler to get right and has a
guaranteed `O(n log n)`. Graham scan and Jarvis march are the other two classics on this
site.
