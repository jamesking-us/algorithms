## The idea

The **convex hull** of a set of points is the smallest convex polygon that contains them
all. Andrew's monotone chain splits it into two halves that are easy to build one at a
time. The **lower hull** runs from the leftmost point to the rightmost along the bottom of
the cloud; the **upper hull** runs back along the top.

First the points are sorted from left to right, and from bottom to top where two have the
same `x`. The blue line shows that order. No pivot and no angles are needed: a sort by
coordinates is enough.

Then the walk. For the lower hull, take the points in sorted order and keep a chain, drawn
in orange. Before a point is added, look at the last two points of the chain and the new
one. If the walk through them turns left, the new point is added. If it turns right or goes
straight on, the last point of the chain is not a corner of the lower hull: it is removed
and turns grey, and the test is repeated. The player links the end of the chain to the new
point for each test and shows the answer as `turn`. When the points run out, the chain is
the lower hull, and its points turn green.

The upper hull is built the same way, walking the sorted points backwards from right to
left. Points that went grey on the way along the bottom are cleared first, because some of
them are corners of the top. The two halves meet at the leftmost and rightmost points;
joined, they are the hull, and `corners` counts its points.

## Why it works

Walking from left to right and turning only left, a chain bends upwards like a smile. When
a point is removed because the walk turns right or goes straight at it, that point lies on
or above the segment from the point before it to the new point, one of which is to its left
and the other to its right. A point on or above a segment between two other points of the
cloud cannot be a corner of the lower hull. Removed points are never needed again.

So after each step the chain is the lower hull of the points seen so far, and after the
last point it is the lower hull of them all. Walking backwards and keeping left turns is
the same argument turned upside down, and gives the upper hull.

The sort by `x` is what makes this work. Every point is seen in an order in which the hull
only ever grows to the right, so the chain never has to look back further than its last
two points. The tie-break by `y` makes the order total; without it, two points with the
same `x` could arrive in either order.

The turn test is the sign of a cross product, exact for whole-number coordinates.

## Cost

Sorting takes `O(n log n)`. Each pass pushes every point once and pops it at most once, so
each makes fewer than `2n` turn tests, and the total after the sort is linear.

**A scattered cloud** makes 44 turn tests in its two passes. Graham scan needs 21 on the
same points, after its sort by direction: each point here takes part in both passes.
**Points in rows: collinear runs** makes 40, **Columns: ties in x, broken by y** 30, and
**Every point is a corner** also 30. As with Graham scan, the number of corners hardly
matters.

The memory is the sorted order and the two chains: `O(n)`.

## Pitfalls

- **Straight on is not a left turn.** In **Points in rows: collinear runs** whole rows of
  points lie along the sides of the hull. Popping on "straight" as well as on "right" keeps
  only the corners. Keeping the points in the middle of a side needs care at both ends.
- **Ties in `x`.** In **Columns: ties in x, broken by y** three columns of points share an
  `x`. Sorting by `x` alone leaves their order up to the sort, and a column's lowest and
  highest points must come first and last. Sort by `y` as well.
- **The repeated ends.** The lower hull ends at the rightmost point and the upper hull
  starts there; both contain the leftmost point too. Drop the last point of each before
  joining them, or the hull lists two corners twice.
- **Fewer than three corners.** A single point is its own hull and needs a special case.
  Points all on one line give a hull of two corners, the two ends.
- **Overflow.** The cross product multiplies two coordinate differences. It needs twice as
  many bits as the coordinates.

## In practice

Monotone chain is the hull algorithm most people write by hand: it is short, needs only a
sort by coordinates and one turn test, and has no special pivot. It is a standard entry in
competitive-programming libraries and appears in many geometry packages.

When the points arrive already sorted by `x`, the sort can be skipped and the hull costs
`O(n)`. The two-chain idea also
gives the upper and lower envelopes of a set of lines, the basis of the "convex hull trick"
that speeds up some dynamic programs.
