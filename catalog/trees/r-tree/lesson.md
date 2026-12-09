## The idea

A k-d tree splits space at points. Rectangles do not fit that well: a rectangle can straddle
any splitting line. An R-tree does not split space at all. It groups the rectangles, gives each
group the smallest box that contains all of its members (its **bounding box**), groups those
groups, and so on up to a single root. A search then opens a group only if its box meets the
query.

On the plane, the rectangles `R1`, `R2`, ... are drawn as outlines, with their names at their
centres. The boxes of the tree's nodes, `N1`, `N2`, ..., are drawn in the node-box colour. The
tree beside the plane shows the same nodes: the leaves hold rectangles, and every inner node
holds the nodes below it. Every node has at most `capacity` entries (three in **Nine
rectangles, three to a node: leaves split and the root splits**), and every node except the
root at least half of that, rounded down. All the leaves are at the same depth.

**Insert** has three steps:

1. **Choose a leaf.** From the root down, go into the child whose box would grow the least in
   area to take the new rectangle; on a tie, the one with the smaller area. The note lists the
   growth of every child.
2. **Add** the rectangle to the leaf, and enlarge the boxes on the way back up.
3. **Split** a node that has one entry too many, with Guttman's quadratic split. The two
   entries that would waste the most area if they shared a box start two groups. The remaining
   entries are handed out one at a time, the one with the strongest preference first, to the
   group whose box grows less. If the node was the root, a new root is made above the two
   halves, and the tree is one level taller.

**Search** starts at the root and opens every child whose box meets the query. Nodes and
rectangles that do not meet it are marked as rejected; those that do are marked active, and
rectangles that meet the query are marked as found. The query is the outline in the target
colour.

## Why it works

A node's box contains every rectangle below it. So if the query misses the box, it misses all
of them, and the whole subtree can be skipped without looking inside. That is the only rule the
search needs, and it is correct whatever groups the inserts chose. Grouping affects only the
speed: a good grouping gives small boxes that overlap little, and a query then meets few of
them.

The tree stays balanced because it grows at the root. A split never makes a leaf deeper; only a
root split adds a level, and it adds it above every leaf at once. Since every node other than
the root is at least half full, the height is `O(log n)`.

In **Two searches: whole nodes are skipped by their boxes**, the first query, in the lower
left, finds R1, R2, R3 and R7 and never opens N6, the whole upper-right half of the tree. The
second query, in the upper right, skips N3 and the five rectangles under it.

## Cost

| Operation | Time |
|---|---|
| Insert | O(log n) levels, O(capacity) work per level, plus O(capacity²) for a quadratic split |
| Search | O(log n) when the boxes on the way do not overlap; O(n) in the worst case |
| Memory | O(n) |

The worst case for search is real: if every box overlaps the query, every node is opened. The
quality of the grouping is everything, and it depends on the order of the inserts. **Rectangles
along a diagonal, four to a node** shows a friendly case: rectangles that are close in space
also arrive close in time, and the leaves end up as compact runs along the diagonal.

## Pitfalls

- **Choosing a leaf by overlap with the rectangle.** The child to go into is the one whose box
  grows least, not the one that already overlaps the rectangle most. Without the area rule,
  boxes grow without bound.
- **Forgetting to enlarge the boxes on the way up.** Every ancestor of the changed leaf must
  grow to cover the new rectangle, or later searches miss it.
- **Splits that leave a group under the minimum.** When one group needs all the remaining
  entries to reach the minimum fill, it must take them all. The quadratic split here does.
- **Touching rectangles.** Decide whether boxes that share only an edge overlap. Here they do:
  boxes are closed.
- **Seeds.** The two seeds are the pair that wastes the most area together. Starting from the
  first two entries instead gives poor groups for sorted input.

## In practice

R-trees, introduced by Antonin Guttman in 1984, are the standard index for spatial data:
PostGIS's GiST indexes, SQLite's R*Tree module, Oracle Spatial and many GIS tools use them. The
R*-tree improves the insert with a split that also minimises overlap and perimeter, and with
"forced reinsertion" of some entries when a node first overflows, which tends to give much
better trees. For data known up front, bulk loading (for example Sort-Tile-Recursive, which
sorts by x, cuts into slices, and sorts each slice by y) builds full, tightly packed nodes
directly. Node sizes in practice are chosen so that a node fills a disk page or a few cache
lines, with tens to hundreds of entries rather than three.
