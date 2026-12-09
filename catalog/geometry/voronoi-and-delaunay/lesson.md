## The idea

Given a set of points, the **Voronoi diagram** divides the plane into cells, one per point:
the cell of a point is everything closer to it than to any other point. The **Delaunay
triangulation** joins the points into triangles so that no point lies inside the circle
through the corners of any triangle. The two are duals of each other. Two points share a
Delaunay edge exactly when their Voronoi cells share a side, and each Delaunay triangle's
circumcentre, the centre of its circle, is a corner of the Voronoi diagram.

This topic builds the triangulation first, with the **Bowyer–Watson** algorithm, and then
reads the Voronoi diagram off it.

Bowyer–Watson starts with one huge triangle that contains every point. Its corners lie far
outside the picture, so the edges that reach them run off the edge of the plane. Then the
points are added one at a time. The new point turns orange, and:

1. Every triangle whose circle contains the new point is **bad**. The bad triangles form a
   hole around the point, the cavity. Their circles are drawn in grey, and the variable
   `cavity triangles` counts them.
2. The edges inside the cavity, shared by two bad triangles, are erased.
3. The new point is joined to every corner of the cavity's boundary, drawn in orange.

When every point is in, the triangles that use a corner of the huge triangle are dropped,
and the points turn green. Finally each triangle's circumcentre is marked with a diamond,
and the centres of every two triangles that share an edge are joined in vermilion. An edge
on the outer hull has a triangle on one side only: its Voronoi side becomes a ray that runs
out of the picture.

## Why it works

The empty-circle property is local: if each triangle's circle holds none of the corners of
its neighbours, then it holds no point at all. So it is enough to keep every triangle's
circle empty of the points inserted so far.

When a point is added, exactly the triangles whose circle contains it stop being Delaunay.
They form a connected region that is star-shaped from the new point, so joining the point
to each edge of its boundary gives valid triangles. Each new triangle has a circle that
passes through the new point and is empty, because it fits inside the union of the circles
that were removed. So after every insertion the triangulation is the Delaunay triangulation
of the points so far, plus the huge triangle.

Everything that decides a step is exact. The coordinates are whole numbers from 0 to 60,
and "is `d` inside the circle through `a`, `b`, `c`" is the sign of a 3 by 3 integer
determinant. Circumcentres are fractions; they are turned into floating point only to be
drawn, with one division per coordinate.

## Cost

A Delaunay triangulation of `n` points with `h` of them on the hull has `2n − 2 − h`
triangles and `3n − 3 − h` edges: it is always linear in size, and so is the Voronoi
diagram.

The code here tests every triangle at every insertion, so `in-circle tests` grows like
`n²`. Real implementations find the first bad triangle with a point-location structure and
grow the cavity from it through neighbouring triangles. In random order, that gives
`O(n log n)` expected time.

- **Six points, one at a time** shows the steps one by one. It ends with 5 triangles after
  36 in-circle tests. Its Voronoi diagram has 5 corners, 5 sides between them, and 5 rays,
  one for each point on the hull.
- **A ring, then a point in the middle: a large cavity** places seven points on a ring and
  then one near its centre. That point lies inside the circles of all 5 triangles of the
  ring, so they are all removed at once, and the point is joined to all seven corners. The
  ring points' Voronoi cells are open to the outside; the middle point gets a closed cell
  with seven sides.
- **Eleven points and their Voronoi diagram** ends with 12 triangles after 121 tests, and a
  Voronoi diagram with 12 corners, 14 sides between them, and 8 rays.

## Pitfalls

- **The huge triangle must be large enough.** If one of its corners is inside the circle
  of a triangle of the real points, that triangle is never formed, and removing the huge
  triangle at the end leaves the hull wrong or with gaps. The corners here are about
  10,000 away from points that lie within 60. The generator for this topic also checks
  that no corner falls inside any final triangle's circle, and redraws the points if one
  does.
- **Degenerate input.** Four points on one circle have two valid triangulations, and three
  points on a line make a flat triangle. The in-circle test is then 0, and the result
  depends on how ties are broken. The inputs here avoid both.
- **Rounding.** With floating-point coordinates, the in-circle determinant of nearly
  cocircular points can come out with the wrong sign, and the cavity is then not
  star-shaped. Integer coordinates, or robust predicates, prevent this.
- **Overflow.** Each term of the determinant multiplies two coordinate differences by a
  squared distance: four times the bits of a difference. With the huge triangle's corners
  near 10,000, the terms reach about `10^17`, which needs 64-bit integers.

## In practice

Delaunay triangulations are used to build terrain models and finite-element meshes,
because they avoid long thin triangles: among all triangulations of the points, they
maximise the smallest angle. Voronoi diagrams answer "which site is nearest" questions in
geography, robotics, cell biology and facility planning. Libraries such as CGAL, Triangle,
Qhull (behind `scipy.spatial.Delaunay`) and the `d3-delaunay` JavaScript package all compute
them with exact or robust predicates. Fortune's sweep-line algorithm builds the Voronoi
diagram directly in `O(n log n)`.
