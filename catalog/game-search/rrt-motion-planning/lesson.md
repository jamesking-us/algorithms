## The idea

A robot must get from a start to a goal without touching anything. On a grid that is a
shortest-path search, as in [A* search](../../graphs/a-star/). In continuous space there are
no cells to enumerate, and for an arm with six joints a grid fine enough to be useful has
more cells than can be stored. A **rapidly-exploring random tree** (RRT) does not divide
space at all. It grows a tree of reachable points from the start, one short step at a time:

1. **Sample.** Pick a random point of the space. With a small probability, the **goal
   bias**, pick the goal itself instead.
2. **Nearest.** Find the tree node closest to the sample.
3. **Steer.** Take one step of fixed length from that node towards the sample.
4. **Check.** If the straight segment of that step touches an obstacle, throw it away.
   Otherwise add its end as a new node, with the nearest node as its parent.

Stop when a new node lands within reach of the goal, and read the route back through the
parents.

The plane `space` shows the obstacles as outlined rectangles, the start and the goal. For
the first eight rounds the sample is drawn as a diamond joined to its nearest node, and a
rejected step is drawn as a `blocked` segment. After that only the nodes that are added are
shown. `samples`, `nodes` and `blocked steps` count the work, and the route is highlighted
at the end with its length.

Everything on screen is computed by the code shown: the random points come from the seeded
generator, the collision test is exact segment-against-rectangle geometry, and the square
root in the steering step is Newton's method written out. What is simplified is the robot,
which is a point that can move in any direction in a flat plane.

## Why it works

The nearest-node rule is what makes the tree spread. Each node owns the part of space that
is closer to it than to any other node, and a uniform sample falls in a node's region with
probability proportional to the region's area. Nodes on the edge of the tree own the large
unexplored regions, so they are picked most often and the tree is pulled outwards into
empty space. Nodes in the crowded middle own slivers and are rarely extended. Watch
**open-space**: the tree throws out long branches towards the corners and reaches the goal
after 41 samples with 42 nodes, none of them wasted on a blocked step.

In **wall-with-gap** a wall cuts the plane in two with an opening two units wide. Branches
growing towards samples on the far side run into the wall and are rejected, 26 times in
all, until the branches near the opening get through. The far side then fills quickly, and
the goal is reached after 91 samples by a route of 17 steps. If a route with some clearance
exists, the chance that the tree has found one tends to 1 as the samples grow. That
property is called **probabilistic completeness**.

## Cost

Each round needs the nearest node and one collision check. The nearest node here is found by
comparing the sample with every node, `O(k)` when the tree has `k` nodes, so `k` rounds cost
`O(k²)`. A [k-d tree](../../trees/kd-tree/) brings the search to about `O(log k)`. In real
planners the collision check dominates, since it tests a full robot body against a detailed
scene. The number of rounds has no bound that depends only on the size of the map: it
depends on how hard the free space is to get through, which the next section shows.

## Pitfalls

- **Narrow passages.** A step gets through an opening only if the nearest node and the
  sample happen to line up with it. **narrow-passage** shrinks the gap to half a step: 268
  samples and 150 blocked steps at this seed against 91 and 26. Over thirty seeds the
  median is 174.5 samples against 79.5. The narrower the opening, the smaller the set of
  samples that lead through it.
- **The route is not short.** The tree keeps the first way it finds. The route in
  **wall-with-gap** is 16.9 long and visibly crooked. Real planners smooth the result by
  cutting corners, or use the variant RRT*, which rewires the tree as it grows so that
  routes approach the shortest.
- **Goal bias is a trade.** **no-goal-bias** runs the wall map never aiming at the goal:
  121 samples in place of 91, and a median of 103.5 against 79.5. Some bias pulls the tree
  home once the way is open. Too much, and the tree keeps pushing straight at the goal
  into the wall in front of it.
- **Checking only the end point.** A step whose end is free can still pass through a thin
  obstacle or clip a corner. The whole segment has to be tested, as `crosses` does.
- **Failure proves nothing.** If the samples run out, there may still be a route. A sampling
  planner cannot report that none exists.
- **What this page leaves out.** A point in a plane has no shape, no joints and no limits on
  how it turns. Real robots plan in a space with one dimension per joint, and the steering
  step has to respect what the machine can physically do.

## In practice

RRT dates from 1998 and, with its relatives, is the workhorse of planning for robot arms,
where the space has six or seven dimensions and no grid is feasible. RRT-Connect grows two
trees, one from each end, and tries to join them, which is usually much faster. RRT* and
its informed variants trade time for shorter routes. Probabilistic roadmaps sample the space
once and answer many queries on the resulting graph. Self-driving and drone planners add
the vehicle's dynamics to the steering step, so that every edge is a manoeuvre the vehicle
can actually perform.
