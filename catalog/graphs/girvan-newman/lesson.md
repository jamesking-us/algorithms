## The idea

A network often falls into **communities**: groups of nodes with many edges inside and few
between. Girvan and Newman turned the question around. Instead of looking for the dense
groups, look for the edges *between* them. Those edges are bottlenecks: if two groups are
joined by one or two edges, every shortest path from one group to the other has to cross
them.

The measure is **edge betweenness**: for every pair of nodes, share one unit equally among
the shortest paths between them, and give each edge the total of the shares of paths that
use it. The number on each edge is its betweenness, recomputed after every removal. Then:

1. Remove the edge with the highest betweenness (orange for a moment, then grey).
2. Recompute the betweenness of the edges that are left; it changes, because the paths that
   used the removed edge now go elsewhere.
3. Repeat until no edge is left.

Each time the graph breaks into more pieces, the pieces are the new communities. The number
beside each node is its community, and `communities` counts them.

In **Two clusters joined by one edge** the bridge D – E carries every path between the two
halves, 16 of the 28 pairs, and goes first. That leaves two communities. Further removals
only chip single nodes off the clusters.

## Why it works

Removing edges gives a whole hierarchy of splits, from one community down to single nodes.
Which split to keep? Newman's **modularity** Q compares the number of edges inside the
communities with the number a random graph with the same degrees would put there:

Q = Σ over communities of (edges inside / m) − (sum of degrees inside / 2m)²

where m is the number of edges in the original graph. Q is 0 for the whole graph as one
community and grows when the communities hold more of their own edges than chance would. The
chart plots Q after every removal, and the split with the highest Q is the answer, restored
at the end: edges inside a community turn green, edges between them grey. Here it is worked
in whole numbers, as (4m · Σ inside − Σ degree²) / 4m², so that every language computes the
same value.

Recomputing matters. In **Three triangles in a ring** the three edges between triangles tie
at first, and removing C – D does not split anything. But now the ring is a chain, and all
the traffic between the far ends runs through F – G, whose betweenness jumps from 11 to 18.
It goes next, then I – C, and the three triangles stand apart with Q = 5/12, the best of the
run. Computing the betweenness once and removing edges in that order would not see this.

## Cost

Edge betweenness by Brandes' method costs `O(V · E)`: one breadth-first search from each
node, then one pass back that hands each edge its share. The algorithm recomputes it after
each of the E removals, for **O(E² · V)** in all, which on a sparse graph is about `O(V³)`.
That makes Girvan-Newman a method for networks of a few thousand nodes at most. Space is
`O(V + E)`.

## Pitfalls

- **Not recomputing.** The betweenness after a removal can be very different, as the ring
  shows. Using the first ranking throughout gives poor splits.
- **Reading off the first split.** The first time the graph breaks is not necessarily the
  best split; the hierarchy has to be scored, here by modularity, and the best level kept.
- **Ties.** Several edges can share the highest betweenness. Any choice is defensible, but
  it changes the sequence of splits; this implementation takes the first edge in input
  order, comparing with a small tolerance so that floating-point noise cannot decide.
- **Modularity against the wrong graph.** Q must count edges of the original graph, not of
  the graph with edges removed, or every split looks better as more edges go.
- **A chain has no communities.** **A chain of six nodes** still splits, in the middle
  first (C – D carries 9 pairs), and modularity reaches 0.3; any method will find structure
  if asked. Compare the best Q with what similar random graphs give before trusting it.

## In practice

Girvan and Newman's 2002 paper made community detection a field of its own, and the method
is still the standard example of a divisive, hierarchical approach. It is in NetworkX as
`girvan_newman`. For large networks it has been replaced by faster methods that optimise
modularity directly, such as Louvain and Leiden, or by label propagation, which is nearly
linear. Edge betweenness itself remains useful for finding bottleneck links in
communication and transport networks.
