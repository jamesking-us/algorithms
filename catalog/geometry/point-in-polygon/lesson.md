## The idea

Is a point inside a polygon? Shoot a ray from the point in any fixed direction and count
how many edges of the polygon it crosses. An odd count means inside, an even count means
outside.

The polygon is the blue outline. Each query point gets a letter and an orange ray to the
right, as far as the edge of the picture. The edges are then tested one at a time: the one
being tested is yellow. Where an edge crosses the ray, a diamond appears and `crossings`
goes up by one. After the last edge the point turns green if the count is odd and grey if
it is even.

An edge is tested in two steps. First: does it pass the height of the point, with one end
above the ray's line and the other not above it? Only then: is the place where it passes
that height to the right of the point?

## Why it works

Far to the right, the ray is outside the polygon. Follow it back toward the point. Each
time it crosses the boundary, it goes from outside to inside or from inside to outside. So
the number of crossings tells which side it ends on.

The difficulty is a ray that passes exactly through a corner. Both edges at the corner
touch the ray there: is that one crossing, two, or none? The **half-open rule** settles
it. An edge counts if exactly one of its ends is strictly above the ray's line. A point on
the line is treated as below it.

**Rays through corners: the half-open rule** shows the three outcomes. The ray from A
passes through the corner between the two peaks. Both edges rise from it, so it counts
twice, as if the ray only touched the boundary, which it does. Then the ray leaves
through the right-hand corner, where one edge rises and one falls: that counts once, a
real crossing. Three crossings, inside. The ray from B grazes both peaks. Each peak's
edges both go down, so nothing counts, and B is outside. The ray from E runs along the
bottom edge. A level edge never counts, and the edges at its two ends count once each:
two crossings, outside.

## Cost

One pass over the `n` edges for each point, with constant memory. The division that finds
where an edge passes the point's height is only reached for edges that pass it, so it
never divides by zero.

**A convex polygon** has at most two crossings on any ray. **A U shape: up to four
crossings** shows why counting is needed and not just "is there an edge to the right".

## Pitfalls

- **Treating both ends of an edge alike.** Counting an end on the ray's line as "above"
  for one edge and "below" for the next gives corners counted wrongly. The same comparison
  must be used for both ends of every edge.
- **Points on the boundary.** The answer is consistent but not meaningful: with this rule
  a point on a left or bottom edge counts as inside, and one on a right or top edge as
  outside. If the boundary matters, test for it separately.
- **Floating-point coordinates.** Where the edge passes the point's height is computed
  with a division. For a point very near an edge, rounding can put it on either side.
- **Polygons that cross themselves.** Counting crossings gives the *even-odd* rule: the
  middle of a five-pointed star drawn with five crossing strokes is outside. The other
  common rule counts how often the boundary winds around the point, and calls that middle
  inside. **A five-pointed star** here is drawn as an outline with ten corners, so the two
  rules agree.
- **Holes.** They need no special handling if the edges of every ring are counted.

## In practice

This is how a drawing program decides which shape was clicked, how a map service decides
which district an address is in, and how a game decides whether a unit has entered a zone.
Vector graphics formats let the author choose between the even-odd and the winding rule
for filling shapes.

Real code compares the point with the polygon's bounding box first. For many queries
against one polygon, it is worth preparing the polygon: a convex one can be searched in
`O(log n)` per point, and a general one can be cut into horizontal slabs or put into a
grid.
