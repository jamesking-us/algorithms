## The idea

A ray tracer makes a picture by asking one question over and over: a ray leaves the eye through a
point of the screen; **which shape does it hit first?** The plain way to answer is to test the ray
against every shape and keep the nearest hit. With a million shapes and a million rays that is a
million million tests.

A **bounding-volume hierarchy** answers with far fewer. Put a box round every shape, a box round
every pair of neighbouring boxes, and so on up to one box round the whole scene. The boxes form a
tree. The rule that makes it pay is one sentence: **a ray that misses a box misses everything inside
it**, so one cheap test can dismiss a whole subtree.

The scene on screen is flat, to keep everything visible: the shapes are circles, the boxes are
upright rectangles, the screen is the short line near the `eye`, and each ray is a line from the
eye through a point of the screen. In three dimensions the circles become triangles and the
rectangles become boxes; nothing else changes.

**Building.** Take all the circles and draw their box. Look at which way their centres spread
further, across or up, sort them along that axis, and cut the list in two. Each half gets the same
treatment until a half is a single circle, which becomes a leaf. In the `hierarchy` tree an inner
node shows how many circles are below it and a leaf shows its circle, `c0` to `c15`.

**Tracing.** Start at the root with nothing hit so far. Take a node and test the ray against its
box:

- if the ray **misses** the box, drop the node and its whole subtree;
- if the ray enters the box **further away than the nearest hit found so far**, drop it as well;
- if the node is a leaf, test its circle, and remember the hit if it is the nearest yet;
- otherwise go on to its two children, the one nearer along the ray first.

In **scene**, ray 5 is followed through this one test at a time before the picture is traced. The
legend names the marks: a **box the ray enters**, a **box ruled out**, and the leaf whose **circle is
hit**; each box is marked in the tree and in the scene together. Nine boxes are tested and four of
them are ruled out, two because the ray misses them and two by the second rule: the ray would reach
those boxes, but only after the hit it already has. One circle is tested, where the plain way tests
sixteen. Then all twelve rays are traced, each drawn as far as its first hit, and the `tests` chart
draws, for each ray, the tests it took with the hierarchy against the flat line of testing every
circle.

## Why it works

**Nothing is lost.** A node's box contains every circle below it. If the ray does not pass through
the box it does not pass through any of them, so skipping the subtree skips no hits. The same holds
for the second rule: every point inside a box is at least as far along the ray as the point where
the ray enters it, so a box entered beyond the current hit holds nothing nearer. Every circle that
could be the first hit is therefore still tested, and the answer is exactly the one the plain way
gives. The tests of this topic check that against a separate calculation for every ray.

**The box test** is the slab method. A ray is inside a rectangle while it is between the left and
right sides and between the bottom and top sides at the same time. Each pair of sides gives an
interval of distances along the ray; the ray meets the box if the two intervals overlap, and the
start of the overlap is where it enters. That is two subtractions and two divisions per axis.

**The circle test** puts the ray's points, eye + t × direction, into the circle's equation, which
gives a quadratic in t. No real root means a miss; otherwise the smaller root that is not negative
is the hit.

**Visiting the nearer child first** does not change the answer, only the work. A hit found early
makes the second rule fire more often.

## Cost

Building sorts at every level of the tree: O(n log² n) for a balanced tree as written here,
O(n log n) with a little more care. The tree has 2n − 1 nodes for n shapes.

A ray costs between one box test, when it misses the root box, and every box and every shape, when
the boxes overlap so badly that nothing can be ruled out. For shapes spread through a scene the
typical cost is O(log n): a ray follows a few paths down the tree.

Compare **scene** and **crowd**. Sixteen circles take 106 tests for the twelve rays, where one by
one takes 192. Thirty-two circles take 123, where one by one takes 384. Doubling the scene doubled
the plain cost and added about one and a half tests per ray to the hierarchy's.

The hierarchy is not free for every ray. **gap** follows ray 7, which threads between the circles:
fifteen boxes are tested, seven of them entered, and no circle is even reached, where the plain way
finds the same nothing in sixteen tests. A box is a loose fit round a circle, and a ray can pass through many
boxes without touching what is in them. The saving is in the total over all rays, not in each ray.

## Pitfalls

- **Balanced is not the goal.** Cutting the sorted list in the middle, as in **bunched-median**,
  gives the shallowest tree there is: five levels for twelve circles. **bunched-midpoint** cuts
  halfway along the axis instead, however many circles fall on each side. Its tree is seven levels
  deep, and it takes 70 tests where the balanced tree takes 90. Ten of the circles are bunched at
  the far side. The midpoint cut gives the two large circles near the eye a box of their own, so a
  ray that passes them is done with that side in one test. The median cut must put six circles on
  each side, so its first box stretches from the nearest circle almost to the farthest, most rays
  cross it, and the boxes inside it have to be tested too. What makes a hierarchy good is small
  boxes that few rays enter. The midpoint rule has its own bad cases: its
  depth is not bounded by log n, and a scene can be built that makes its tree a chain.
- **Rays along a side of a box.** When the direction is zero along an axis the division in the
  slab test is by zero. The code here handles that case separately. Many tracers let the division
  produce infinity and rely on the comparisons still coming out right, which needs care with the
  one case that yields not-a-number.
- **Grazing hits.** A ray that just touches a circle has a discriminant near zero, and rounding
  decides whether it counts. Any tracer has such rays; what matters is that the box test never
  rules out a shape the shape test would have hit, so box tests are written to err towards "enters".
- **Moving shapes.** The tree is built for where the shapes are. When they move, boxes must be
  refitted from the leaves up, and after enough movement the tree is poor and is rebuilt.
- **Stopping at the first hit found.** The first circle tested and hit is not always the nearest.
  The search has to go on until every box still waiting is ruled out by distance.

## In practice

This is the structure inside almost every ray tracer, for film rendering and for real-time ray
tracing in games alike; graphics processors have hardware that walks such a tree and tests boxes
and triangles. Production builders choose each cut with the **surface-area heuristic**: the chance
that a random ray enters a box is proportional to its surface area, so the builder estimates the
cost of each candidate cut as area times number of shapes on each side and takes the cheapest. It
is the principled version of what **bunched-midpoint** got right by luck. Trees are also made wider,
four or eight children to a node, so that several boxes are tested with one vector instruction.

What is on screen is the real algorithm in two dimensions with one circle per leaf; real leaves
hold a few triangles each. The square root in the circle test is computed by Newton's iteration only
so that the eight language versions print the same digits; use the library's function in real code.

The same box-in-box idea answers range and nearest-neighbour questions in the
[R-tree](../../trees/r-tree/). A [k-d tree](../../trees/kd-tree/) is the alternative that cuts space
instead of grouping shapes, and it was long a common choice for ray tracing before bounding-volume
hierarchies took over. The [z-buffer](../z-buffer/) answers the same question, what is nearest
along this line of sight, the other way round: shape by shape instead of ray by ray.
