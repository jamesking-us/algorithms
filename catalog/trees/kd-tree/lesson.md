## The idea

A k-d tree is a binary search tree for points with more than one coordinate. Each node
holds one point and splits space with a line through it. Here there are two dimensions:
the root splits on `x`, its children on `y`, their children on `x` again, and so on. Points
on the low side of a node's line go into its left subtree, the rest into its right.

The plane on the left shows the points and the lines; the tree on the right shows the same
structure, each node labelled with its point and noted `x` or `y` for the coordinate it
splits on.

**Build: fifteen points, split at the median** builds the tree from scratch. For each node,
the points still to be placed in its cell turn yellow and are sorted on the node's
coordinate. The median of that list, the point in the middle, turns pink, becomes the node,
and gets its line. It then turns green, and the two halves are built the same way inside
the two smaller cells. The root here is O at `(20, 27)`: seven points have a smaller `x`
and seven a larger one. Its children are G and E, which cut the two halves with horizontal
lines.

Two searches use the finished tree:

- **Nearest neighbour.** The query is the pink diamond `q`. The `cur` pointer walks down,
  and each point it reaches is measured against `q`. The best point so far is vermilion,
  joined to `q`, and the yellow circle around `q` passes through it: no point outside that
  circle can win. A point that does not improve on it turns blue. On the way back up, each
  node's line turns orange while it is tested. If the circle reaches across it, the other
  side is searched; if not, everything beyond the line turns grey, in both views.
- **Range search.** The pink rectangle is the query. A subtree whose cell misses the
  rectangle is skipped whole; the points found inside it turn vermilion.

## Why it works

The median split keeps the tree balanced: each child gets half the points of its parent,
give or take one, so fifteen points make exactly four levels.

The nearest-neighbour search is a branch-and-bound. Suppose the best distance so far is
`d`, and a node's line is at distance `g` from `q`. Every point on the far side of the line
is at least `g` from `q`, because the straight path to it has to cross the line. So if
`g ≥ d`, nothing there can be nearer, and the whole subtree can be dropped. The near side
is searched first, because the answer is most likely there and a small `d` early on prunes
more.

All distances are compared squared, so they stay whole numbers: `g² ≥ d²` decides the same
thing as `g ≥ d`, with no square root. The notes print the test with the numbers, for
example "The line through A is 9 away: 9² = 81 ≥ 20".

## Cost

Building sorts at every level: `O(n log² n)` as done here, or `O(n log n)` with a linear
median selection or presorting. The tree takes `O(n)` space.

A nearest-neighbour search usually measures `O(log n)` points, but there is no such
guarantee: in the worst case every cell has to be opened, and the search is `O(n)`. A
range search that reports `k` points costs `O(√n + k)` in two dimensions on a balanced
tree.

The `measured` and `skipped` counters show this on the fifteen points:

- **Nearest neighbour: most of the tree is skipped** queries `(16, 29)`. O, the root, is
  already the answer, at a squared distance of 20. Every line except O's is too far away,
  so 7 points are measured and 8 skipped.
- **Nearest neighbour across the root's line** queries `(19, 21)`, just left of O's line.
  The left side offers nothing better than O at 37, but the line is only 1 away, so the
  right side is opened and E, at `(25, 21)` and 36 away, wins. 11 points are measured and 4
  skipped.
- **Range search: every point in a rectangle** finds 4 points in `[16, 34] × [8, 30]` after
  measuring 12 and skipping 3.

## Pitfalls

- **Pruning against the cell, not the point.** The test is the distance to the splitting
  line, not to the point that owns it. A point can be far away while its line is close.
- **Equal coordinates.** When several points share the median coordinate, they must all go
  to a fixed side, or the search can look on the wrong side. Here the sort breaks ties on
  the other coordinate and then on the point's number, so the order is always the same.
- **Updating the bound.** The best distance shrinks during the search, so later prune tests
  must use the current value, not the one at the start of the walk.
- **High dimensions.** In 10 or 20 dimensions almost every cell touches the search ball,
  and a k-d tree is no faster than a linear scan. Approximate methods take over there.
- **Insertions and deletions.** Adding points one at a time without rebuilding can
  unbalance the tree; deleting a node means finding a replacement from a subtree that
  splits on a different coordinate.

## In practice

k-d trees are a standard index for low-dimensional points: nearest-neighbour lookups in
graphics and robotics, `scipy.spatial.KDTree`, the neighbour search in scikit-learn, and
point-cloud libraries such as PCL and nanoflann. They are usually built once over a fixed
set, with several points per leaf to cut the depth. Data that changes all the time, or
that has extent rather than being points, is more often put in an R-tree or a grid.
