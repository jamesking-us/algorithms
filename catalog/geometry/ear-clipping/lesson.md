## The idea

To **triangulate** a polygon is to cut it into triangles whose corners are the polygon's own
corners, along diagonals that stay inside it. Every simple polygon with `n` corners can be
cut into exactly `n − 2` triangles. Ear clipping finds them one at a time.

An **ear** is a corner whose triangle, made with its two neighbours, lies inside the
polygon. Then the diagonal between the two neighbours is a safe cut: cutting the ear off
leaves a simple polygon with one corner fewer. Repeat until a single triangle is left.

The walk goes round the polygon and tries each corner in turn. The corner being tried is
orange, and its candidate triangle is drawn in orange. Two tests decide:

1. **Is the corner convex?** The polygon must turn left there. At a **reflex** corner, one
   that points inwards, the triangle lies outside the polygon. `test` says so, and the walk
   moves on.
2. **Is the triangle empty?** No other corner of the polygon may lie inside it or on its
   edge. The player links the candidate to each corner it tests. If one is inside, `test`
   names it, and the walk moves on.

If both pass, `test` says the corner is an ear. Its triangle turns green and stays, the
corner is clipped and turns green, and the outline of what is left of the polygon is
redrawn. `triangles` counts the triangles. The walk continues with the next corner.

## Why it works

The **two ears theorem** (Meisters, 1975) says that every simple polygon with more than
three corners has at least two ears that do not overlap. So the walk always finds an ear
within one round of the polygon, and after `n − 3` clips the last three corners are the
last triangle.

At a convex corner the triangle lies on the inner side of both edges at the tip. If no
other corner is in the triangle, no edge of the polygon enters it either. An edge that did
would have to go in and out through the triangle's sides, but it cannot cross the two sides
at the tip, which are edges of the polygon itself, and a straight edge cannot cross the
third side twice. So the diagonal is inside the polygon, and cutting along it splits off
exactly that triangle.

Only reflex corners need testing. If any corner lies in the triangle, the one deepest
inside it, farthest from the diagonal towards the tip, is reflex: the boundary comes in to
it and has to turn back. The code therefore skips convex corners, which is why the player
links the candidate only to some of the corners.

Both tests are cross products, exact for whole-number coordinates. The test counts a corner
on the triangle's edge as inside, so a diagonal that would run along the boundary is
refused.

## Cost

Each candidate costs a pass over the remaining corners, and a full round of failed
candidates may come before an ear: `O(n³)` in the worst case as written, `O(n²)` in typical
use. Keeping a list of the current ears, and rechecking only the two neighbours of each
clipped ear, brings the worst case down to `O(n²)`.

**A five-pointed star** clips its eight triangles from nine candidates, with 12 corners
tested against them. **A comb: reflex corners block many ears** needs 15 candidates for ten
triangles. Its first two candidates, A and B, are convex but hold the inner corners F and E
in their triangles. **A hook that curls inwards** needs 13 candidates for eight triangles,
and its outer corners B, C and D are blocked by the inner corners G and H at first; they
are clipped only after the curl has been cut away.

## Pitfalls

- **Orientation.** The convexity test assumes the inside is on the left, that is, corners
  listed counter-clockwise. **An arrow listed clockwise** would make every convex corner
  look reflex. The code checks the sign of the area first, with the shoelace formula, and
  walks the corners the other way when it is negative.
- **Corners on the triangle's edge.** A corner exactly on the diagonal must block the ear,
  or the triangulation gains a triangle that touches the boundary in the middle of a side.
  Use `≥ 0` in the inside test, not `> 0`.
- **Straight corners.** A corner where the boundary goes straight on is not an ear: its
  triangle would be flat. The code treats it as reflex, and it is clipped once cutting a
  neighbour has made it convex. Treating it as convex adds a triangle with no area.
- **Polygons that are not simple.** If the boundary crosses itself, there may be no ear at
  all and the walk would never end. The code stops after a full round without an ear.
- **Holes.** Ear clipping needs one boundary. A polygon with holes is first joined into one
  boundary by cutting a bridge from each hole to the outside, then clipped.

## In practice

Ear clipping is the standard way to triangulate polygons for drawing: graphics cards draw
triangles, so every filled polygon in a game, a map or a font renderer is cut into them
first. Libraries such as earcut (used by Mapbox) are tuned versions of exactly this walk,
with a list of reflex corners and a spatial index to make the inside test fast.

Faster algorithms exist. Splitting the polygon into monotone pieces triangulates it in
`O(n log n)`, and Chazelle showed that `O(n)` is possible, though his algorithm is far too
complex to use. For the polygons met in practice, ear clipping is fast enough and much
simpler.
