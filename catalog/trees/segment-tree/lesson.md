## The idea

Suppose you need the sum of a stretch of an array, again and again, while the array keeps
changing. Adding up the stretch each time is `O(n)` per question. A table of prefix sums
answers in `O(1)`, but one changed value means rewriting up to `n` entries. A segment tree
does both jobs in `O(log n)`.

It is a binary tree of sums. Each leaf holds one value of the array. Each parent holds the
sum of its two children. So every node holds the sum of one stretch of the array: the root
the whole of it, the root's children the two halves, their children the quarters, and so on
down to single values.

On screen, `values` is the data. The array `tree` is drawn twice, the way a heap is: as a
row of bars and, above it, as the tree the row stands for. The root is `tree[0]` and the
children of `tree[i]` are `tree[2i+1]` and `tree[2i+2]`. With eight values the tree has 15
nodes, and the last eight are the leaves, in the order of the values. Under `values`, the
bracket `query` is the range being summed and the bracket `node` is the stretch that the
tree node being visited stands for.

A query walks down from the root and sorts every node it meets into one of three cases,
named in the legend:

- The node's stretch lies outside the query: *Ruled out*. It adds nothing, and nothing
  below it is visited.
- The node's stretch lies inside the query: *Answer*. Its stored sum is used whole, and
  nothing below it is visited.
- The stretch is partly inside: *Being examined*. Both children are asked.

In **Build over eight values, then three range sums**, the sum of everything is a single
read of the root. The sum of positions 2 to 6 is put together from three nodes: `tree[4]`
for positions 2 to 3, `tree[5]` for 4 to 5, and the leaf `tree[13]` for position 6. The sum
of position 3 alone walks down to one leaf.

An update changes one leaf and then recomputes each of its ancestors from that ancestor's
two children. **A point update repairs one path to the root** sets `values[3]` to 9 and
rewrites four nodes; the sum of positions 1 to 5 is 26 before and 29 after.

## Why it works

The tree keeps one promise: every parent is the sum of its two children. From that, every
node is the sum of its stretch. The build fills the leaves and then the parents from the
last one back to the root, so both children of a node are ready before the node is. An
update can only spoil the nodes whose stretch contains the changed position. Those are the
leaf's ancestors, one on each level, and the update repairs them from the bottom up.

A query is correct because the nodes marked *Answer* have stretches that do not overlap and
that together cover the query exactly.

It is fast because of where the partly covered nodes can be. On any level, only two nodes
can be partly inside the query: the one that contains its left end and the one that contains
its right end. Only a partly covered node passes the question on to its children, so a query
visits at most four nodes on any level.

Nothing here is special to addition. Any operation that combines two neighbouring stretches
into one will do: minimum, maximum, greatest common divisor. Replace the `+` and the 0 and
the same tree answers range-minimum queries.

## Cost

| Operation | Time |
|---|---|
| Build | O(n) |
| Range sum | O(log n) |
| Point update | O(log n) |

The tree has `2 × leaves - 1` cells, where `leaves` is `n` rounded up to a power of two, so
fewer than `4n`. In **Six values in a tree sized for eight** two leaves are padding. They
hold 0, which changes no sum. The node that would stand for positions 4 to 7 has only 4 and
5 to stand for, and the `node` bracket shows just that part.

## Pitfalls

- **Which ends are included.** Here both ends of every range are included, in the query
  and in each node's stretch. Mixing that with "up to but not including" is the classic
  segment tree bug.
- **Splitting a node.** The left child takes `lo..mid` and the right child `mid+1..hi`. An
  overlap or a gap of one position gives wrong sums only for some queries, which makes it
  hard to spot.
- **Too small an array.** `2n - 1` cells are enough only when `n` is a power of two.
  Allocating `4n` is the common safe choice.
- **The wrong padding.** Padding must not change any answer: 0 for sums, but plus infinity
  for minimums.
- **Updating the leaf and stopping.** Every ancestor holds a sum that includes it.
- **Overflow.** The root holds the sum of everything, which may need a wider type than the
  values do.
- **Range updates.** Adding 5 to every value from 2 to 6, one point at a time, costs
  `O(n log n)`. The fix is **lazy propagation**, which parks a pending change on a node
  until something needs to go below it. It is not shown here.

## In practice

None of the eight languages here has a segment tree in its standard library; it is written when it is
needed. It fits anywhere a summary of a range is wanted over data that changes: totals and
minimums over a window of measurements, "how many scores lie between a and b" on a live
leaderboard, the first block with enough free space in an allocator, and sweep-line
algorithms in computational geometry.

If the data never changes, prefix sums answer range sums in `O(1)` and a sparse table does
the same for minimums. If sums are all that is needed, a Fenwick tree does the same work in
a single array of `n` cells with a few lines of code. The segment tree earns its extra
memory when the operation has no inverse, as minimum and maximum do not, or when ranges must
be updated as well as queried.
