## The idea

Clipping a polygon is harder than clipping a segment: cutting off a corner of the polygon
must add new corners along the window's edge, and the result must still be one closed
polygon. Sutherland–Hodgman reduces the problem to something simple. A convex window is the
intersection of half-planes, one per edge, so clip against one edge's line at a time.

The window is drawn in lavender, listed counter-clockwise so that its inside is on the left
of every edge. The polygon being clipped is orange. Each pass draws the line through one
window edge in pink and walks round the polygon edge by edge, from `S` to `E` (the two ends
are linked as each edge is looked at). For each edge it emits zero, one or two vertices of
the output:

| `S` | `E` | output |
|---|---|---|
| inside | inside | `E` |
| inside | outside | the crossing |
| outside | inside | the crossing, then `E` |
| outside | outside | nothing |

Inside vertices turn green and outside ones grey; crossings are new diamond-shaped points
numbered 1, 2, 3, … The output grows in blue, and the variables panel lists it by name next
to the pass's `input`. When the pass ends, the output becomes the polygon for the next pass.

## Why it works

One pass keeps exactly the part of the polygon on the inner side of one line. Walking the
boundary, the output follows the polygon while it is inside, and whenever the boundary
leaves and later re-enters, the output runs straight along the line from the exit crossing
to the entry crossing. That is the boundary of the polygon intersected with the half-plane.

Intersecting with the half-planes one after another gives the intersection with all of
them, which is the window, because the window is convex. Convexity is the whole requirement
for the window; the polygon being clipped can be any shape, even one that crosses itself.

A crossing is computed from the signed distances of `S` and `E` to the line, which are cross
products `s` and `e` of opposite sign: the crossing is `S + (E − S)·s / (s − e)`. No angle and
no square root is needed.

## Cost

Each pass is linear in the number of vertices it receives, and a pass can add at most one
vertex per edge it cuts. With a window of `m` edges and a polygon of `n` vertices, the work is
`O(m·(n + m))`, usually close to `O(m·n)`. In **An arrow through a rectangle** the arrow has 7
corners; the four passes create 6 crossings and end with 9 vertices.

## Pitfalls

- **One polygon, even when the answer is two.** When the window cuts a concave polygon into
  separate pieces, the output is still a single list of vertices. The pieces are joined by
  edges that run along the window's edge, out and back over the same stretch. **A U cut in
  two** clips the bottom of a U: the two arms come out joined by a bridge along the bottom of
  the window, from (6, 4) to (14, 4) and back from (11, 4) to (9, 4). The bridge encloses no
  area, so filling the polygon is correct, but drawing its outline shows a stray line.
  Algorithms such as Weiler–Atherton or Greiner–Hormann produce separate pieces instead.
- **The window must be convex.** For a concave window, clipping against each edge's whole
  line cuts away parts that are inside the window.
- **Orientation.** The inside test depends on the window being listed counter-clockwise. A
  clockwise window clips everything away.
- **Points on the line.** A vertex exactly on the clip line counts as inside here. Treating
  it as outside instead would create a crossing at the vertex itself, a duplicate point.
- **Nothing left.** If a pass removes every vertex, later passes have nothing to do. The
  code must allow an empty polygon rather than read the last vertex of an empty list.

## In practice

This is the classic way to clip triangles to the viewing volume in a 3-D pipeline, where the
"window" is the six planes of the view frustum and the polygons are triangles, which are
convex, so no bridges arise. **A triangle over a pentagon** shows the typical result: a
convex polygon whose corners are a mix of crossings and the window's own corners. Graphics
cards still clip this way, one plane at a time, although most of the work is avoided by
guard-band clipping, which lets triangles extend past the screen and discards the pixels
outside instead.
