## The idea

Given the corners of a polygon in order, its area is

    area = ½ · |x₀·y₁ − x₁·y₀ + x₁·y₂ − x₂·y₁ + … + xₙ₋₁·y₀ − x₀·yₙ₋₁|

one term for each edge: `x` times the next corner's `y`, minus the next corner's `x` times
`y`. Written out as a table of `x` and `y` columns, the products cross from row to row like
the laces of a shoe, which gives the formula its name.

The table on screen is that calculation by hand. Each row is a corner. For the edge from a
corner to the next one, the player links the two corners and fills in the row: the two
products, their difference as `term`, and the running `sum`. `twice the area` follows the
sum. At the end, `area` is half of its absolute value, and `orientation` says which way
round the corners go.

On the plane, each term is drawn as a triangle from the origin O to the edge. A term is
exactly twice the signed area of that triangle: positive, green, when the edge goes
counter-clockwise around O; negative, grey, when it goes clockwise.

## Why it works

Walk around a polygon that runs counter-clockwise, as in **A hexagon, counter-clockwise**.
The edges on the far side from O, B to C through E to F, sweep counter-clockwise around O:
their triangles cover the polygon and also the region between it and O, and they add. The
edges on the near side, F to A and A to B, sweep clockwise: their triangles cover exactly
the region between the polygon and O, and they subtract. What is left is the polygon, once.
The running sum shows it: it dips to −16 after the first edge, climbs to 396, and comes back
down to 342 after the last.

The same holds wherever O is, inside the polygon or outside, because every point of the
plane is covered by the triangles as many times counter-clockwise as clockwise, except the
points inside the polygon, which are covered once more counter-clockwise. That is also why
the sign tells the orientation: list the corners clockwise and every term changes sign.

Each term is a cross product, `x₀·y₁ − x₁·y₀`, the same quantity that decides left and
right turns in the hull algorithms. With whole-number coordinates the sum is a whole number
and exact; the area is that number halved, so it is a whole number or ends in `.5`.

## Cost

One pass over the corners, two multiplications and a subtraction per edge: `O(n)` time and
`O(1)` extra memory. Every input here takes one step per corner.

## Pitfalls

- **Orientation.** **The same hexagon, clockwise: the sign flips** gives −342: the same
  area, with a minus sign. Take the absolute value for the area, and keep the sign when the
  orientation matters, for instance to decide which side of each edge is inside.
- **Inward corners are fine.** **An L-shape: a corner that points inwards** has a reflex
  corner at D, and the formula needs no special care: the sum is 248 and the area 124,
  the 14 × 5 and 6 × 9 rectangles it is made of.
- **A polygon that crosses itself.** **A bow tie crosses itself: its halves cancel** has two
  triangles of area 36, one traced counter-clockwise and one clockwise. The sum is 0. For a
  self-intersecting polygon the formula gives each region's area times how many times the
  boundary winds around it, which is not the area of the shape you see.
- **Closing the polygon.** The last term pairs the last corner with the first. Forgetting it
  is the most common bug, and the result is wrong by twice the area of one triangle.
- **Large or distant coordinates.** Each product is roughly the square of the coordinates,
  and with floating point the terms can be large and nearly cancel. Moving the origin to
  one of the corners first, so that the products are small, keeps the rounding error down;
  with integers, make sure the products fit in the integer type.

## In practice

The shoelace formula is how geographic information systems, CAD programs and polygon
libraries compute areas, and its sign is the standard test for whether a ring of corners is
listed clockwise or counter-clockwise. The same sums, weighted by the coordinates, give the
centroid of the polygon.

It is the plane case of Green's theorem, which turns an area integral into a line integral
around the boundary. In three dimensions the same idea gives the volume of a closed
triangulated surface as a sum of signed tetrahedra from the origin, one per face.
