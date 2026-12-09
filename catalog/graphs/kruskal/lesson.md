## The idea

Sort the edges by weight and go through them, cheapest first. Keep an edge (blue) if its two
ends are not yet connected by the edges kept so far. Discard it (grey) if they are, because
it would close a cycle. There is no start node: small fragments of tree appear all over the
graph and merge until one tree is left.

"Are these two nodes already connected?" is answered by a **union-find** structure. Every
node points at a leader, and following the pointers leads to the root of its fragment. Two
nodes are connected exactly when they have the same root. Keeping an edge joins two fragments
by pointing one root at the other.

## Why it works

The kept edges are always part of some minimum spanning tree. When an edge e is about to be
kept, it leaves the fragment that contains one of its ends, and no cheaper edge does: a
cheaper edge leaving that fragment would have been examined earlier, found to join two
separate fragments, and kept, and then it would not be leaving the fragment now. So e is a
cheapest edge across that border, and the exchange argument from Prim's algorithm applies: a
minimum spanning tree that contains the kept edges but not e can swap one of its
border-crossing edges for e without getting heavier.

A discarded edge joins two nodes that the kept edges already connect, so no tree that
contains the kept edges can use it.

## Cost

Sorting takes `O(E log E)` and dominates. With path compression and union by size, each
union-find operation takes practically constant time. The sorted order and the two union-find
arrays take `O(V + E)` space.

## Pitfalls

- **Comparing leaders instead of roots.** `leader[u] == leader[v]` is not the test. Follow the
  pointers to the root with `find` first, and join the roots, not the nodes.
- **Searching for a cycle the slow way.** Running a graph search over the kept edges for every
  candidate works but costs `O(V)` each time. Union-find is the point of the algorithm.
- **Disconnected graphs.** In the **Disconnected graph** input six edges are kept for eight
  nodes: one tree per island, a spanning forest. A single spanning tree exists only if
  V − 1 edges were kept.
- **Ties.** Edges of equal weight are taken in input order here. In the **Equal weights**
  input that keeps E–F, B–C and G–H, where Prim's algorithm takes A–B, B–C and C–D. Both
  trees total 10.

## In practice

This implementation examines every edge so that you can see each one accepted or rejected.
Real code stops as soon as V − 1 edges have been kept: in the network input that would skip
the last five. Kruskal's algorithm is the natural choice for sparse graphs and for edges that
arrive already sorted. Stop it k − 1 edges early and the fragments are k clusters. Union-find
is worth knowing on its own: it answers connectivity questions while edges are still being
added.
