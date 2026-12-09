## The idea

Arrays have good tools for ranges: prefix sums, Fenwick trees, segment trees. Trees have paths,
and a path between two nodes is not a range of anything. Heavy-light decomposition fixes that.
It cuts the tree into vertical **chains**, lays the chains out one after another in an array,
and guarantees that every path is the union of only `O(log n)` stretches of that array.

The graph `tree` is rooted at node 0, and each node carries the value in the row `values` at
its number. The decomposition has three passes, each announced by a note:

1. **Sizes.** A depth-first search finds the size of every subtree, shown beside each node.
   Each node's **heavy child** is the child with the largest subtree; the edge to it is heavy,
   and the edges to its other children are light.
2. **Chains.** Heavy edges join into chains, drawn as heavy edges, and the top node of each
   chain is marked as a chain head. A second depth-first search hands out positions, always
   following the heavy child first, so each chain fills consecutive positions of `base`. The
   number beside each node becomes its position.
3. **Prefix sums.** `prefix[i]` is the sum of `base[0..i-1]`, so any stretch `base[l..r]` sums
   to `prefix[r + 1] - prefix[l]`, two reads.

A path query then climbs chain by chain. While the two ends are on different chains, the end
whose chain head is deeper adds the stretch from its position up to its head (the bracket
`segment`), and jumps over the light edge above the head. When both ends share a chain, one
last stretch between them finishes the sum. The panel counts the `segments`.

In **Fifteen nodes: two paths that cross several chains**, the path from 13 to 12 takes two
stretches: the chain 3, 7, 12, and then 0, 1, 4, 9, 13, which is one chain from the root.

## Why it works

Each chain is laid out from its head downwards without gaps, because the second search visits a
node's heavy child immediately after the node. So the part of a path that lies on one chain is
one contiguous stretch of `base`.

The bound comes from the light edges. If the edge from `u` down to `v` is light, `v` is not the
heavy child, so some sibling's subtree is at least as large as `v`'s, and
`size(v) ≤ size(u) / 2`. Going down a light edge at least halves the subtree size, so on any
path from a node up to the root there are at most `log₂ n` light edges. A path between two
nodes goes up from each end to their lowest common ancestor, so it crosses at most `2 log₂ n`
light edges, and touches at most `2 log₂ n + 1` chains.

The climbing loop always moves the end whose chain head is deeper. That end's chain cannot
contain the lowest common ancestor unless both ends are already on the same chain, so its
stretch lies wholly on the path.

**A path that lies on one chain is one range** queries the same tree from 13 up to 0 and from 9
to 1: each is a single stretch. **A complete binary tree: a chain down every left edge** is the
other extreme. Every light edge halves the size exactly, and the path from 7 to 14, between the
two outermost leaves, needs four stretches.

## Cost

| Step | Time |
|---|---|
| Decomposition (two depth-first searches) | O(n) |
| Prefix sums | O(n) |
| Path sum | O(log n) stretches, each O(1) here |
| Path sum with updates (segment tree over base) | O(log² n) |
| Memory | O(n) |

With prefix sums the values cannot change. To allow updates, put a Fenwick tree or a segment
tree over `base` instead: each stretch then costs `O(log n)`, and a path `O(log² n)`.

## Pitfalls

- **Heavy child by size, not depth.** Choosing the child with the deepest subtree ("long-path
  decomposition") does not give the halving argument, and paths can cross `√n` chains.
- **Laying out light children first.** If the depth-first search does not visit the heavy child
  first, chains are not contiguous in `base`.
- **Comparing the wrong depths.** The loop compares the depths of the chain **heads**, not of
  the two nodes. Comparing the nodes can climb past the lowest common ancestor.
- **Edge values.** When values sit on edges rather than nodes, store each edge's value at its
  lower node, and leave out the lowest common ancestor's own position in the last stretch.
- **Recursion depth.** Both searches are recursive here. A path of a million nodes overflows
  most call stacks; production code uses an explicit stack.

## In practice

Heavy-light decomposition is the standard tool for path queries with updates on static trees in
competitive programming: path sums, path maximum, "add x to every node on a path". The same
order of positions makes every subtree a contiguous range too, so subtree queries come free. It
also gives a simple `O(log n)` lowest common ancestor: climb chains until both ends share one,
then take the shallower node.

For trees whose shape changes (links and cuts), link-cut trees play the same role with chains
that change over time. For path queries without updates, binary lifting with precomputed
aggregates is a common alternative.
