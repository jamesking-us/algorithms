## The idea

A directed line splits the plane in two. Keep the half on its left, and call that a
**half-plane**. Given `n` of them, the task is to find the region that lies in all of them
at once. It is always convex, because each half-plane is, and it may be empty. Linear
programming in two variables asks exactly this, and so does finding the part of a room that a
guard in a convex corner can see.

The lines are named by letters and drawn with a dot in the middle of the segment that
defined them; the left of each is the side kept. Four more lines, `s`, `e`, `n` and `w`, are
the sides of the picture, so that the answer is always a bounded polygon.

The lines are taken in order of their direction, counter-clockwise from east. The line
being added turns pink. The lines that still bound the region sit in a **deque**, a list
that can lose items at either end; it is shown as the row of letters `deque`, and its lines
are orange. The orange chain joins the points where neighbouring lines of the deque cross:
the boundary of the region found so far.

A new line can cut off the corner at the back of the deque. If so, the last line no longer
bounds the region: it turns grey and leaves. The same can happen at the front. When neither
end is cut off any more, the new line joins the back. At the end, the front and back trim
each other the same way, and the chain closes into the green region, with its number of
`corners` and its `area`.

## Why it works

Sorting by direction makes the boundary of the answer appear in order: walking round a
convex polygon counter-clockwise, the direction of its sides only ever turns left. So each
new line, if it bounds the region at all, comes after every line already in the deque.

A corner at the back of the deque that lies outside the new half-plane is not part of the
answer, and nor is the line that made it, between the corner and the new line. Removing it
leaves a shorter chain that is still correct for the lines seen so far. The front works the
same way, because the directions wrap round: the newest lines can reach round and cut off
the oldest corners.

Two lines with the same direction are a special case: they never meet, and only the inner
one matters. Two lines with opposite directions and nothing between them make the region
empty straight away.

## Cost

Sorting the directions takes `O(n log n)` time. After that every line joins the deque once
and leaves it at most once, so the sweep is `O(n)`, and the whole is `O(n log n)`. The
memory is the deque, `O(n)`.

**Eight lines, two of them redundant** ends with six corners and an area of about 176. Lines
`F` and `G` are each overtaken by a line further in, and all four sides of the picture are
dropped. **Two lines: the sides of the plane close the region** keeps both of its lines and
needs three of the sides of the picture to close a five-cornered region. **Parallel lines:
the inner one of each pair wins** has three pairs of parallel lines. When a line arrives with
the same direction as the back of the deque, the inner of the two stays, and the region comes
out as a quadrilateral with an area of 29.25. **Two facing strips: nothing is left** has
line `C` cut off four lines in a row, leaving too few to close a region.

## Pitfalls

- **Sort by angle without the angle.** Comparing directions by `atan2` costs time and
  rounding. The upper-half test and a cross product order two directions exactly.
- **Check the back before the front.** Both loops are needed, and the final trimming of the
  ends against each other, too. Without it, corners at the joint between the last and first
  lines survive although they are outside.
- **Parallel lines.** Their crossing point does not exist: compare them first and keep the
  inner one, or the code divides by zero.
- **An empty or flat answer.** When the half-planes only touch, the sweep can leave three
  lines meeting in a single point. The area tells that case apart: zero area means no region.
- **Bound the region.** Without the four sides of the picture, the answer can be unbounded,
  and the deque then holds lines whose corners are at infinity.
- **Tolerances.** The test for "outside" uses a small margin. Without one, rounding decides
  whether a corner exactly on a line survives.

## In practice

Half-plane intersection solves linear programs with two variables, and through duality it
also gives convex hulls. Robot motion planning uses it to find the free space near an
obstacle, and graphics uses it to clip polygons to a convex window, and to compute the
kernel of a polygon: the points from which the whole of it is visible. For many dimensions,
linear programming solvers take over, but the two-dimensional sweep is short, exact on whole
numbers, and easy to check by eye.
