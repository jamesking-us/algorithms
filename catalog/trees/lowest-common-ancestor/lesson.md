## The idea

The lowest common ancestor of two nodes in a rooted tree is the deepest node that has both of
them below it (a node counts as its own ancestor). The direct method walks both nodes up one
parent at a time until they meet, which costs `O(depth)` per query, up to `O(n)`. Binary
lifting prepares a table in `O(n log n)` so that every query takes `O(log n)` jumps.

The table `up` has one row per power of two. Row `1 up` holds each node's parent, row `2 up`
its grandparent, row `4 up` the ancestor four levels above, and so on. The root counts as its
own parent, so a jump that would go past the top stops at the root. On screen, the tree is
drawn with each node's depth beside it, and the columns of `up` are the nodes.

The build has two parts. A breadth-first search from the root, using `queue`, finds every
node's depth and parent, which fills row `1 up`. Each further row comes from the row above it:
going up `2^k` levels is going up `2^(k-1)` levels twice, so
`up[k][v] = up[k-1][ up[k-1][v] ]`. The two reads for each cell flash in the table.

A query has two phases.

1. **Equal depths.** Let `a` be the deeper node and `diff` the difference in depth. Write
   `diff` in binary and, for each 1 bit `k`, jump `a` up by `2^k` with one table read. Now `a`
   and `b` are at the same depth. If they are the same node, it is the answer.
2. **Climb together.** For `k` from the largest down to 0, look at the ancestors `2^k` above
   both. If they differ, the meeting point is higher still, so both jump. If they are equal, the
   jump might overshoot the lowest common ancestor, so neither moves. At the end, `a` and `b`
   are different children of the answer, and one more read of row `1 up` gives it.

The nodes a climber leaves are marked *Processed*, where it stands *Being examined*, and the
answer *Answer*.

## Why it works

Every whole number is a sum of distinct powers of two, so phase 1 lifts `a` by exactly
`diff` levels in at most `log n` jumps. In **One node is an ancestor of the other: lifting the
deeper one is enough**, node 12 is three levels below node 3: one jump of 1 and one of 2 land on
3 itself, and the query ends there.

Phase 2 keeps one promise: `a` and `b` are different nodes at the same depth, so their lowest
common ancestor is strictly above them. A jump is taken only when it keeps that promise. Taking
jumps from the largest power down is a binary search for the highest level at which the two
paths are still apart: it is like writing that distance in binary, one bit at a time. When no
jump is left, the paths are apart at `a` and `b` and together one level up.

In **Two queries: lift the deeper node, then lift both until they would meet**, nodes 9 and 10
are at depth 3. The jumps of 8, 4 and 2 all land on the same node, so they are refused; the
jump of 1 takes them to 4 and 5, which differ; the parent of 4 is 1, the answer.

## Cost

| Operation | Time |
|---|---|
| Build (depths and parents) | O(n) |
| Build (the table) | O(n log n) |
| Query | O(log n) |
| Space | O(n log n) |

The table has `⌈log₂ n⌉` rows, enough for a jump as long as any path in the tree. In **A path
ten levels deep: seven levels climbed in three jumps**, node 10 is seven levels below node 11,
and 7 = 4 + 2 + 1. A walk one parent at a time would take seven steps for that phase alone; in
a tree of a million nodes, a deep query takes at most 20 jumps per phase.

## Pitfalls

- **Overshooting.** In phase 2, jumping when the two ancestors are equal can skip past the
  lowest common ancestor to some higher common ancestor. Only unequal ancestors are safe.
- **Forgetting phase 1's early exit.** If one node is an ancestor of the other, the two are equal
  after phase 1; going on to phase 2 and taking a parent then gives the wrong answer.
- **No parent for the root.** Pointing the root at itself (or at a sentinel) keeps every table
  entry valid; leaving it undefined breaks the row-by-row build.
- **Too few rows.** The rows must cover the deepest possible depth, `n - 1`, not just `log₂` of
  a typical depth.
- **Recursion depth.** A depth-first search to find parents can overflow the stack on a path of
  a million nodes; the breadth-first search used here cannot.

## In practice

Lowest common ancestors give distances in trees (depth of `a` + depth of `b` − 2 × depth of
their ancestor), the meeting point of two versions in a version-control history, the most
specific shared category in a taxonomy, and the routing point between two hosts in a tree
network. The same table answers "the `k`-th ancestor of v" directly, and with an extra value per
cell it gives the minimum or maximum edge weight on any path.

There are faster schemes. An Euler tour of the tree turns LCA into a range-minimum query, which
a [sparse table](../sparse-table/) answers in `O(1)` after `O(n log n)` preparation; Tarjan's
offline algorithm answers a batch of queries in nearly linear time with union-find. Binary
lifting is popular because it is short, needs no other structure, and works on a tree that grows
by adding leaves.
