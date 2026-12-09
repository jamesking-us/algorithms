## The idea

Binary search works because each step throws away half of what is left. Centroid decomposition
does the same for a tree. A **centroid** of a tree of `n` nodes is a node whose removal leaves
no piece of more than `n / 2` nodes. Remove it, and repeat in every piece that is left. The
centroids found this way form a new tree, the **centroid tree**: its root is the first
centroid, and the children of each centroid are the centroids of the pieces it left behind.

On the left is the graph `tree`; on the right the `centroid tree` grows as centroids are found.
Each round on the left does two things:

1. **Sizes.** A depth-first search from the piece's entry node counts the size of every subtree
   within the piece, with the piece hung from the entry. The numbers beside the nodes are those
   sizes.
2. **The walk.** Start at the entry. If some neighbour, other than the one the walk came from,
   has a subtree of more than half the piece, step into it. When there is none, the current
   node is a centroid. The nodes walked through are marked as active.

The centroid is then marked as removed, its edges are drawn as cut, and it is added to the
centroid tree. Each neighbour that is still in play starts a piece of its own.

**A path of nine: the centroids are the midpoints, as in binary search** removes 4, then 2 and
6, then the quarter points: the centroid tree is the shape of a binary search over nine
positions.

## Why it works

Every tree has a centroid, and the walk finds one. Hang the piece from the entry. If the walk
is at `u` and some child `v` has `size(v) > total / 2`, the walk moves to `v`; at most one
child can be that large. The part above `v`, everything outside `v`'s subtree, then has fewer
than `total / 2` nodes, so the walk never needs to go back. It moves only away from the entry,
so it stops, and where it stops every child is at most half and the part above,
`total - size(u)`, is less than half too, because `size(u)` was more than half when the walk
entered `u`. That is exactly the definition of a centroid.

The sizes are computed once per piece, from the entry, and the walk reuses them. For the part
above `u` it needs no new number: it is enough that the walk came from there.

Each piece has at most half the nodes of the piece that contained it. So after `k` levels of
the centroid tree a piece has at most `n / 2ᵏ` nodes, and the centroid tree is at most
`log₂ n + 1` levels deep. Every node of the original tree lies in one piece per level, at most
`O(log n)` pieces in all.

**Fifteen nodes: the walk starts at a leaf and climbs to the centroid** enters the tree at node
13, deep down. The sizes are then measured from 13, and the walk climbs through 9, 4 and 1 to
reach 0. **A long arm: the walk to the centroid follows it** starts at 0, at the top of a long
arm, and walks down it to 3.

## Cost

| Step | Time |
|---|---|
| One level of the centroid tree (sizes and walks in every piece) | O(n) |
| The whole decomposition | O(n log n) |
| Depth of the centroid tree | at most log₂ n + 1 |
| Memory | O(n) |

The pieces at one level are disjoint, so the searches at that level touch each node and edge a
constant number of times. There are `O(log n)` levels.

## Pitfalls

- **Recounting sizes from the centroid.** The sizes are valid only for the piece as hung from
  its entry. Use them for the walk, then recount from scratch in each new piece; reusing them
  after the removal gives wrong centroids.
- **Forgetting removed nodes.** Every search must skip removed nodes, or it leaks out of its
  piece into the rest of the tree.
- **Stepping back.** The walk must not step back to the node it came from. That neighbour's
  "subtree size" in the hung tree is meaningless for the walk, and stepping back can loop.
- **Confusing the centroid tree with the original.** A centroid's parent in the centroid tree
  is usually not adjacent to it in the original tree. Distances must still be measured in the
  original tree.

## In practice

Centroid decomposition is a divide and conquer for paths. Every path in the tree passes through
exactly one centroid that is the highest of its nodes in the centroid tree, so a question about
all paths (how many have length k, or weight below a limit) splits into one question per
centroid about paths through it, each answered in time linear in its piece: `O(n log n)` or
`O(n log² n)` in all.

It also answers "nearest marked node" queries online: every node keeps the best distance seen
by each of its `O(log n)` centroid ancestors, so a query and an update both take `O(log n)`
distance lookups. The same halving idea appears in separator theorems for planar graphs and in
parallel algorithms on trees, where the depth of the recursion is the depth of the centroid
tree.
