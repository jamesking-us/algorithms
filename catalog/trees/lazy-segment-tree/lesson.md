## The idea

The plain segment tree answers a range sum in `O(log n)` and absorbs a change to **one**
value in `O(log n)`. Ask it to add 3 to every value from position 2 to 6 and it has to make
five point updates, and adding to a range of length `m` costs `O(m log n)`. Lazy propagation
brings a range update down to `O(log n)` as well.

The tree is the same: every node stands for a stretch of the array and holds its sum. A
range update walks down exactly as a range query does, and stops at the same nodes, those
whose stretch lies entirely inside the range (marked *Answer*). For such a node, the sum of
its stretch after adding `d` to each of its `len` values is `sum + d × len`, so the node can
be brought up to date at once. What it cannot do cheaply is update the nodes below it. So
it leaves them a note, its **tag**: "every value below me still owes `d`". On screen the tag
is the `+3` beside the node.

The tag must be paid before anything looks below the node. Whenever an update or a query is
about to go down into a tagged node's children, it first **pushes the tag down**: each child
gets the addition applied to its own sum and adds the amount to its own tag, and the parent's
tag is cleared. Tags therefore only ever move down, one level at a time, and only on paths
that some later operation actually walks.

On screen, the `tree` is drawn with every node in its own column; the leaves, left to right,
are the positions of `values`. Under `values`, the bracket `query` is the range of the
current operation and `node` the stretch of the node being visited. The bars of `values`
keep the starting values: nothing writes to them after the build, because the additions are
recorded only in the tree.

In **Add 3 to positions 2 to 6, then two range sums**, the addition stops at the node for
positions 2 to 3, the node for 4 to 5, and the leaf for 6. The first two get a tag `+3`. The
sum of positions 3 to 5 then needs to go below the node for 2 to 3, so its tag is pushed down
to the leaves 2 and 3 first.

## Why it works

The invariant has two halves. A node's sum is the true sum of its stretch, counting every
addition applied to the node or to any of its ancestors' stretches, except the tags still
held by its ancestors. And a node's tag is an amount that its own sum already includes but
its children's sums do not.

A query that stops at a node never goes below it, so the node's sum, which is correct apart
from tags above it, must not depend on those tags. That is why every operation pushes tags
down on its way: by the time it reaches a node, every ancestor's tag has been pushed down,
and the node's sum is exactly right. After an update changes the children of a node, the
node's sum is recomputed from them on the way back up, as in a plain segment tree.

In **Two additions overlap: the older tag is pushed down before the newer one lands**, the
node for positions 0 to 3 holds `+2` when an addition of 5 to positions 0 to 1 arrives. The
walk must go below that node, so the `+2` goes down first, to the nodes for 0 to 1 and 2 to
3. Then the node for 0 to 1 takes the 5 as well, and its tag becomes `+7`. The order matters
only in this sense: no node's children may be changed while it still holds a tag.

## Cost

| Operation | Time |
|---|---|
| Build | O(n) |
| Range add | O(log n) |
| Range sum | O(log n) |

Pushing a tag down touches two children, a constant amount of work at a node the walk visits
anyway, so both operations visit the same `O(log n)` nodes as a plain segment-tree query. Each
node stores one more number, its tag.

**Add to everything: one node changes, and a later query carries the tag down** shows the
trade-off at its extreme. Adding 10 to the whole array updates only the root. The sum of
position 0 then pushes the tag through three levels to reach the leaf, and the sum of positions
5 to 7 pushes it down the right half. The work of the update is done later, by the queries, and
only where they need it.

## Pitfalls

- **Forgetting to push in queries.** A query that goes below a tagged node without pushing
  reads children whose sums are out of date. Push in every operation that descends.
- **Adding `d` instead of `d × len` to a sum.** The tag is per value; the sum covers `len`
  values. For range minimums instead of sums, the stored minimum grows by just `d`.
- **Replacing a tag instead of adding to it.** Two pending additions add up. For other kinds of
  update, such as "set every value to x", combining tags needs its own rule, and mixing
  "set" and "add" needs care about which came first.
- **Tags at leaves.** A leaf has no children to owe anything to. Here leaves never get a tag;
  if they do, the tag must not be counted twice.
- **Recomputing the parent.** After the recursive calls, the node's sum must be rebuilt from
  its children; a stale parent breaks every later query that stops there.

## In practice

Lazy segment trees are the standard tool for problems that mix range updates with range
queries: adding a value to a time window of a schedule and asking for totals, painting
intervals and asking how much is painted, or maintaining an array under "add x to a range"
and "minimum of a range" in competitive programming. The same pattern works with any update
that can be applied to a whole node at once and combined with another pending update.

If only range additions and point reads are needed, a Fenwick tree over the differences of
the array is simpler. A Fenwick tree with two arrays can even do range additions with range
sums. The lazy segment tree is the general tool when the operations are less regular, and the
plain [segment tree](../segment-tree/) is enough when every update touches one value.
