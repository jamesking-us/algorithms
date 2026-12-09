## The idea

The **diameter** of a tree is the length of its longest path: the two nodes farthest
apart, and the distance between them. Trying every pair would take a search from every
node. Two searches are enough.

1. Start anywhere (pink). Search the tree and find the node **farthest** from the start
   (purple). The number beside each node is its distance from the start; the light blue
   edges are the paths the search found.
2. Start again from that farthest node. The node farthest from *it* is the other end of a
   longest path, and its distance is the diameter. Following the parents back from it
   marks the path.

In **A branching tree of twelve nodes** the first search starts at E, in the middle of
the tree, and ends at J, six steps away. The second search from J reaches K at distance
8, and the path J, I, F, C, A, B, E, H, K is a diameter. Starting at E was arbitrary: any
start leads to an end of some longest path.

## Why it works

Let a – b be a longest path and u the node farthest from the start s. A tree has exactly
one path between any two nodes, so the paths from s to a, to b and to u share a beginning
and then branch apart. Because u is at least as far from s as a and b are, the branch that
leads to u is, from the point where it leaves the path a – b, at least as long as the part
of a – b it could replace. Exchanging the two gives a path that ends at u and is at least
as long as a – b: a longest path with u at one end. The second search, from u, then finds
the node farthest from u, which is the other end.

The argument uses only that every edge weight is non-negative, so it holds for weighted
trees too. **Weighted edges: most steps is not longest** shows why the weights matter: the
path with the most edges, G, F, B, C, D, E, has length 1 + 9 + 2 + 2 + 2 = 16, but the
diameter is G, F, B, C, H at 1 + 9 + 2 + 6 = 18.

## Cost

Each search visits every node once and every edge twice (once from each end): **O(V)** for
a tree, which has V − 1 edges. The two searches together are still `O(V)`, against
`O(V²)` for a search from every node. The distances and parents take `O(V)` space.

## Pitfalls

- **Graphs with cycles.** The two-search trick is only correct on trees. In a general
  graph the farthest node from an arbitrary start need not be an end of a longest shortest
  path, and finding the diameter takes all-pairs shortest paths.
- **Negative weights.** The exchange argument needs non-negative edges. With a negative
  edge the farthest node from the start can be the wrong end.
- **Ties.** Several nodes can be equally far. Any of them will do: in **Four legs from one
  centre, with a tie** the second search from R finds T and V both at distance 5 and keeps
  the first in node order, T. The diameter is the same either way.
- **Searching only once.** The first farthest node is only one end. Its distance from the
  start is not the diameter unless the start happened to be the other end.

## In practice

Tree diameters come up in network design (the worst-case delay across a tree of links),
in phylogenetics (the most divergent pair of species in a tree), and as a building block
in competitive programming: the centre of a tree, which minimises the greatest distance
to any node, is the middle of a diameter. For weighted trees the same two passes work with
depth-first search; the order of the search does not matter, only that each node gets the
length of its unique path from the start.
