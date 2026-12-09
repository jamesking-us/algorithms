## The idea

A **matching** pairs up nodes along edges, each node with at most one partner. A matching
grows along an **augmenting path**: a path from one free node to another whose edges
alternate between outside the matching and inside it. Swap every edge on it, in for out,
and there is one more pair. Berge's theorem says a matching is largest exactly when no
augmenting path is left, so the whole job is to find such paths.

In a bipartite graph a breadth-first search finds them easily: from a free **root** (pink),
step out along an unmatched edge to an **odd** node (blue), back along its matched edge to
an **even** node (yellow), and so on. Light blue edges are this search tree; orange edges
and nodes are the matching.

In a general graph this search can miss a path. An odd cycle lets a node be reached both
ways: in **One blossom on the way to the free node** the search from R reaches C as an odd
node, by B → C, and so never leaves C along an unmatched edge. But C can also be reached as
an even node, the long way round the cycle B, F, E, D, C, and from there the edge C – T
leads to the free node T.

Edmonds' insight was to detect such a cycle and **shrink** it. When the search finds an
edge between two even nodes (here D – E, drawn purple), the two tree paths from them back to
the root meet at a node called the **base** (B). The odd cycle through the base is a
**blossom** (purple nodes). Every node on it can be reached with an even number of steps,
one way round or the other, so the whole blossom behaves as a single even node: its odd
nodes are queued and searched from, as the note says. From C the search reaches T.

When the path is flipped, the blossom is **expanded**: the path goes round the cycle in
whichever direction gives the right alternation. The note lists the path: T C D E F B A R.
Four pairs now cover all eight nodes.

## Why it works

Shrinking a blossom keeps the answer intact: the contracted graph has an augmenting path
if and only if the original one does. A path that reaches the blossom can always be
continued round it to the base, choosing the direction that ends on a matched edge, because
the cycle is odd and the base is the one node of it not matched inside it. So no path is
lost by treating the blossom as one node, and none is invented.

Blossoms can contain blossoms. In **A blossom inside a blossom** the first odd cycle,
R, A, B, D, C, shrinks into R. Then the edge F – A joins two even nodes again, and the second
cycle, which runs through the first blossom, swallows it together with E and F. From E the
search reaches the free node T, and the path T E F A B D C R winds through both.

The implementation does not rebuild the graph. Each node keeps the base of the outermost
blossom that holds it; nodes with the same base count as one. When a blossom shrinks, the
odd nodes on it get new parent pointers pointing the other way round the cycle, so that
following parents and partners back from the free node walks the expanded path.

If the search from a root runs out, no augmenting path starts there, and none ever will
later in the algorithm: that root stays free. In **Two nodes must stay free**, X is the
only link between P, Q and the triangle S, T, U. Once X is matched with P, the search from Q
finds nothing, and the search from U shrinks the triangle into a blossom but still finds
no free node.

## Cost

Each search from a root visits every edge a constant number of times, and each blossom it
shrinks costs `O(V)` to relabel bases. A search can shrink at most `O(V)` blossoms, so a
search costs `O(V²)`, and there is one search per free node: **O(V³)** in all, which is how
this textbook version is usually stated. Micali and Vazirani's algorithm reaches
`O(E · √V)`, the same bound as Hopcroft-Karp for bipartite graphs, but it is famously hard
to implement. Space is `O(V)` for partners, parents, bases and flags.

## Pitfalls

- **Using the bipartite search on a general graph.** It can give up on a root from which
  an augmenting path exists: from R in **One blossom on the way to the free node** it would
  never reach T, and the matching it ends with need not be largest.
- **Forgetting the odd nodes of a blossom.** They become even when the blossom shrinks and
  must be added to the queue, or paths that leave the blossom from them are missed.
- **Walking the path the wrong way round the blossom.** The parent pointers of the odd
  blossom nodes must be reset when the blossom is formed; otherwise the flipped path does
  not alternate.
- **Edges inside a blossom.** An edge between two nodes with the same base is inside a
  blossom and must be skipped, or the search shrinks the same cycle again.

## In practice

General matching pairs up things that are not split into two sides: players in a
round-robin pairing, kidney donors and recipients in exchange programmes, atoms in chemical
structures, and the odd-degree nodes that the Christofides heuristic for the travelling
salesman pairs up (with weights, solved by the weighted version of the blossom algorithm).
NetworkX's `max_weight_matching` and the LEMON and Boost graph libraries implement blossom
algorithms. Edmonds' 1965 paper, *Paths, Trees, and Flowers*, is also where the idea that
"efficient" should mean "polynomial time" was first argued.
