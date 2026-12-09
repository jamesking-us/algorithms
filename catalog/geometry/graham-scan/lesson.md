## The idea

The **convex hull** of a set of points is the smallest convex polygon that contains them
all: the shape a rubber band takes when it is stretched around nails. The task is to list
its corners in order.

Graham scan starts from a point that is certainly a corner: the lowest one, and the
leftmost of those if several are equally low. It turns pink. Every other point is then
sorted by its direction as seen from that pivot, counter-clockwise. The blue loop shows
this order.

Now walk the points in that order and build the hull as a chain, drawn in orange. Before a
new point is added, look at the last two points of the chain and the new one. If the walk
through those three turns left, the chain is still convex and the new point is added. If it
turns right or goes straight on, the last point of the chain cannot be a corner: it is
removed and turns grey, and the test is repeated with the shorter chain. The player links
the end of the chain to the new point for each test and shows the result as `turn`.

After the last point the chain is closed and turns green, and `corners` counts its points.

## Why it works

Two facts hold after every step. The chain turns left at each of its points. And every
point handled so far is on or inside the polygon made by the chain and the line back to the
pivot.

A removed point is never needed again. Call it `q`, the chain point before it `p`, and the
new point `r`. The sort puts `q` between `p` and `r` as seen from the pivot. A right turn
at `q` means `q` is on the pivot's side of the line from `p` to `r`. So `q` is inside the
triangle of the pivot, `p` and `r`, and a point inside a triangle of other points is not a
corner of the hull.

When the points run out, the chain is a polygon that turns left everywhere and contains
every point. That is the convex hull.

The turn test is the sign of a cross product: for points `a`, `b`, `c` it is
`(b.x − a.x)(c.y − a.y) − (b.y − a.y)(c.x − a.x)`. Positive means left, negative right,
zero straight. No angle is ever computed, not even for the sort: comparing two directions
around the pivot is the same turn test.

## Cost

Sorting takes `O(n log n)` comparisons. The walk after it is linear: each point joins the
chain once and leaves it at most once, so there are fewer than `2n` turn tests however the
points lie.

**A scattered cloud** has 14 points: 21 turn tests remove 9 points and leave 5 corners.
**A triangle holds everything** removes 10 of its 13 points in 21 tests. **Every point is
a corner** needs only 10 tests for 12 points, because nothing is ever removed. The number
of corners hardly matters, which is the main difference from Jarvis march.

The memory is the sorted order and the chain: `O(n)`.

## Pitfalls

- **Points in the same direction.** Two points on one ray from the pivot compare as equal
  by the turn test. They must be ordered nearer first. **Points in rows: collinear runs**
  has several such runs: three points along the bottom side, three on a diagonal, and two
  straight above the pivot.
- **Straight on is not a left turn.** Treating it as one keeps points in the middle of a
  side, like C and K on the bottom row. Keeping them on purpose is harder than it looks: the
  points on the last side, back toward the pivot, then arrive in the wrong order.
- **Floating-point coordinates.** For three points nearly on a line, rounding can give the
  cross product the wrong sign. The hull then gains or loses a point, and the sort may be
  handed comparisons that contradict each other. Whole-number coordinates are exact.
- **Overflow.** The cross product multiplies two coordinate differences. It needs twice as
  many bits as the coordinates do.
- **Fewer than three corners.** One point, or points all on one line, give a hull that is
  a point or a segment. Code that uses the result must expect that.

## In practice

A common variant, Andrew's monotone chain, sorts the points by `x` and then `y` and builds
the lower and upper halves of the hull with the same turn test. It needs no pivot and no
sort by direction, and it is what most hand-written hull code uses. General libraries often
use quickhull instead, which also works in three dimensions.

Hulls are a first step in many geometric tasks: a cheap outer shape for collision checks,
the farthest pair of points, the smallest enclosing rectangle, and the outline of a region
in mapping software.
