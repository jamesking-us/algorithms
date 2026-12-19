## The idea

Games and physics engines must find out, many times a second, which shapes touch. Testing every
pair in detail is expensive, so the work is split into phases.

**Broad phase.** Compare the **bounding boxes**: the smallest upright rectangles around each
shape. Two boxes miss each other exactly when one is entirely to the left of, right of, above or
below the other. Boxes that miss prove that the shapes miss. Boxes that overlap only say "look
closer".

**Separating axis theorem (SAT).** Two convex polygons are apart exactly when some straight line
separates them, and then a line parallel to one of their edges does. So, for every edge of either
polygon, take the direction at right angles to it, the **axis**. Project both polygons onto it,
each becoming an interval. If the intervals leave a gap on any axis, the shapes are apart. If
every axis overlaps, they collide, and the axis with the smallest overlap gives the shortest push
that separates them.

**GJK** (Gilbert, Johnson and Keerthi) asks the same question differently. The **Minkowski
difference** A − B is the set of all points a − b, with a in A and b in B. The shapes share a
point exactly when A − B contains the origin. GJK never builds A − B. It asks only for **support
points**, the point of A − B furthest in a given direction, which is the furthest point of A in
that direction minus the furthest point of B in the opposite one. It keeps a **simplex** of up to
three such points and heads towards the origin. When the triangle contains the origin, the shapes
meet. When a support point fails to get past the origin, they are apart.

The plane **shapes** shows A and B, their boxes, and, for SAT, each axis through the origin with
the two projections drawn along it. The table **axes** gives the intervals and the overlap on each
axis, as distances along it, and marks the smallest overlap so far. After a collision, the push
and B in its pushed-out place are drawn. The plane **A − B** shows the Minkowski difference, the
origin, GJK's simplex and the direction it searches next.

## Why it works

If two convex shapes do not meet, take the closest pair of points, one on each. The line halfway
between them, at right angles to the segment joining them, separates the shapes. For polygons, the
closest points involve a vertex of one and an edge of the other, or two parallel edges, and the
separating line can be taken parallel to that edge. So checking the edge normals is enough. If
none shows a gap, no line separates the shapes, and they meet.

GJK works because the support point in direction d is as far towards d as A − B reaches. If even
that point is not past the origin, the origin lies beyond A − B in that direction, so A − B does
not contain it. Otherwise each step keeps the two or three points nearest the origin and turns d
towards it, and the simplex either surrounds the origin or proves it is outside.

## Cost

SAT checks n + m axes, each needing a projection of all n + m vertices, so O((n + m)²) for
polygons with n and m vertices. GJK needs only support queries, each O(n + m) or faster on a
precomputed shape, and usually finishes in a few steps. It also works for curved convex shapes, such
as circles and capsules, which have no edges to give SAT its axes.

**Overlapping: every axis overlaps, and the smallest overlap pushes B out.** A is a quadrilateral
and B a triangle that overlap at a corner. All seven axes overlap. The smallest overlap, 1.57,
is along the normal of A's second edge, and the push (1.54, −0.31) moves B just clear. GJK finds a
triangle around the origin.

**The boxes overlap but the triangles do not.** Two right triangles face each other across a
diagonal gap. Their boxes overlap, so the broad phase cannot decide. SAT finds a gap on A's
second axis, the normal of its slanted edge, and stops. GJK's second support point, the third
point of A − B it looks at, stops short of the origin.

**Two squares sharing part of an edge.** The squares meet along x = 0. Four axes show an overlap
of exactly 0: the shapes touch, and no push is needed. In the plane A − B, the origin lies on the
boundary, and GJK finds it on a segment between two support points.

## Pitfalls

- **Only convex shapes.** A concave shape must be split into convex pieces, or its hull must be
  used, which reports collisions in its dents.
- **Touching counts.** Whether shapes that only touch collide is a choice. Here overlaps of 0
  count as touching, and GJK treats the boundary of A − B as inside.
- **Floating point.** Near-parallel edges give axes with tiny overlaps, and a pushed-out shape
  often still touches. Engines add a small tolerance, or a margin around each shape.
- **Normal length.** Comparing overlaps between axes needs each overlap measured in the same
  units. The table divides by each axis's length. Forgetting this picks the wrong axis.
- **Fast objects.** A small fast object can pass right through another between two frames.
  Continuous collision detection sweeps shapes along their motion to catch it.

## In practice

Physics engines run a broad phase over thousands of objects with sorted box lists or bounding
volume hierarchies (see **ray tracing with a bounding-volume hierarchy**), then GJK on the remaining pairs. GJK is paired with
EPA, the expanding polytope algorithm, to find how deep the shapes overlap, which SAT gives
directly. SAT is popular for boxes and small polygons, where the axes are few. Both rest on the
same geometry as **segment intersection test** and **half-plane intersection**: a convex shape is
the region on the inner side of all its edges.

Stand-ins: the shapes are small convex polygons with whole-number corners, and only one pair is
tested.
