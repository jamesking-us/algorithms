## The idea

The **diameter** of a set of points is the largest distance between two of them. The two
points that are farthest apart are always corners of the convex hull, so the question
becomes: which two corners of a convex polygon are farthest apart? Measuring every pair
takes `n(n − 1)/2` measurements. **Rotating calipers** needs only about `2n`.

Picture a pair of calipers, two parallel jaws, closed around the polygon. Lay one jaw, the
pink **caliper**, along an edge of the polygon. Slide the other jaw, the **opposite
caliper**, in from the far side until it touches the polygon: it touches the corner
farthest from that edge, which is marked in orange. A corner touched by one jaw and a
corner touched by the other are an **antipodal pair**. The farthest two corners are one of
those pairs.

The algorithm lays the first jaw along each edge in turn, counter-clockwise. For each edge
it moves the orange corner forward while the next corner is farther from the edge, and the
opposite caliper turns with it. Then it measures the two antipodal pairs it has found: each
end of the edge with the orange corner. The player links each pair as it is measured,
`pairs measured` counts them, and the farthest pair so far is drawn in vermilion with its
squared length as `best d²`. At the end the two corners of the diameter are marked.

## Why it works

Take the two farthest corners, `a` and `b`. The lines through `a` and through `b` at right
angles to `ab` have the whole polygon between them: a corner beyond either line would be
farther from the other end. So `a` and `b` are touched by two parallel supporting lines,
which makes them antipodal. Turn both lines together, keeping them parallel and touching the
polygon, until one of them lies along an edge. That edge has `a`, say, as one end, and the
other line still touches `b`, which is therefore a corner farthest from the edge. An end of
an edge and a corner farthest from it is exactly a pair the algorithm measures.

The orange corner only ever moves forward. As the edge turns counter-clockwise, the corner
farthest from it also moves counter-clockwise, never back. So over the whole walk it goes
round the polygon once, and the work is linear.

"Farther from the edge" needs no distance. For an edge from `i` to `k`, the cross product
of `k − i` and `j − i` is the distance of `j` from the edge times the edge's length. The
length is the same for every `j`, so comparing cross products compares distances. And the
diameter is compared as a squared length, so no square root is taken anywhere.

## Cost

There is one step per edge, the orange corner moves round the polygon once, and two pairs
are measured per edge: `O(n)` in all, after the hull is known. Building the hull first, if
the input is a cloud of points, costs `O(n log n)`.

**An irregular octagon** measures 16 pairs out of the 28 possible, and **Twelve corners**
measures 24 out of 66. **Long and thin** and **Parallel sides** measure 12 out of 15: for
small polygons the saving is small, and the gap grows with `n`. A few pairs are measured
twice, from consecutive edges that share the orange corner; that costs a little and keeps
the loop simple.

## Pitfalls

- **Parallel edges.** In **Parallel sides: ties for the farthest corner** every edge has a
  parallel edge opposite it, so two corners tie for farthest. The loop stops at the first of
  them, because it moves on only while the next corner is strictly farther; the second is
  measured from the next edge. Moving on when the next corner is equally far works too, as
  long as the choice is made the same way every time.
- **Going all the way round.** In **Long and thin** the first pair measured, A and D, looks
  like the answer. The true diameter, C to A, turns up only when the caliper lies along the
  short edge from C to D. Stopping early, or measuring only one end of each edge, can miss
  it.
- **The polygon must be convex and counter-clockwise.** The test for "farther from the
  edge" assumes the inside is on the left of every edge. A clockwise list must be reversed,
  and a cloud of points needs its hull first.
- **Fewer than three corners.** One point has no diameter, and two points are their own
  answer; the loop assumes at least three.

## In practice

The same walk solves a family of problems on a convex polygon in linear time, by keeping
different jaws: the **width** (the smallest distance between two parallel supporting
lines), the **smallest enclosing rectangle** (four calipers at right angles, used for
oriented bounding boxes in graphics and robotics), the largest triangle with corners on the
polygon, and the largest distance between two convex polygons. Shamos used the technique
for the diameter in 1978; Toussaint named it rotating calipers in 1983 and showed many of
its other uses.

For points that are not already a convex polygon, build the hull first with Graham scan or
monotone chain. On random points the hull is usually small, so the calipers cost almost
nothing next to the hull.
