## The idea

Some parts of a network are single points of failure. A **bridge** is an edge whose removal
splits the graph. An **articulation point**, or **cut vertex**, is a node whose removal
does. The obvious test is to remove each one in turn and check whether the graph still
holds together, which is one whole search per edge and per node. One depth-first search
is enough to find them all.

The search keeps two numbers for every node, shown in the two rows of the table:

- `disc`, the moment the node was discovered: 1 for the first node, 2 for the next, and so on;
- `low`, the smallest `disc` that can be reached from the node by going down the search
  tree any number of steps and then along at most one edge that is not in the tree. It is
  also the number beside each node in the drawing.

`low` answers the question "how high can this part of the tree climb without using the
edge it hangs from?". It starts equal to `disc` and can only fall. It falls when the search
meets an edge leading back to a node already on the current path: such an edge turns grey,
because it closes a cycle and nothing on a cycle can be a bridge. It falls again when a
child returns with a smaller `low`, since whatever the child can reach, the parent can
reach through the child.

When the search returns from a child `v` to its parent `u`, it compares `low[v]` with
`disc[u]`. Bridges and cut vertices turn pink as they are proved, with a note giving the
two numbers.

## Why it works

In a depth-first search of an undirected graph every edge either belongs to the tree or
joins a node to one of its own ancestors. No edge runs sideways between two branches,
because the search would have followed it and made it a tree edge. So the only way out of
the subtree under `v`, other than the tree edge from `u`, is an edge up to an ancestor, and
`low[v]` records the highest ancestor such an edge reaches.

- **Bridge.** If `low[v] > disc[u]`, nothing under `v` reaches `u` or anything above it.
  Take away the edge `u`–`v` and that subtree is cut off. If `low[v] <= disc[u]`, some
  edge climbs back to `u` or higher, the tree edge lies on a cycle, and losing it does no
  harm.
- **Cut vertex.** If `low[v] >= disc[u]`, nothing under `v` reaches *above* `u`. Take away
  `u` itself and that subtree is cut off from the rest. The test is weaker by one: reaching
  `u` is no help when `u` is the node that disappears.
- **The root** has nothing above it, so the test would always succeed there and says
  nothing. The root is a cut vertex exactly when it has two or more children in the tree,
  because no edge joins one child's subtree to another's.

**Two cycles joined by a bridge** shows all of this. The triangle ends with `low` 1
everywhere and the square with `low` 4: each cycle shares the number of its highest node.
Between them `low[D] = 4 > disc[C] = 3`, so C–D is a bridge and C is a cut vertex. Inside
the square `low[E] = 4 = disc[D]`: that is enough to make D a cut vertex, and not enough to
make D–E a bridge.

**Bow tie: a cut vertex but no bridge** separates the two ideas. Every edge is on a
triangle, so there is no bridge, yet the two triangles meet only at C. In **A tree: every
edge is a bridge** nothing ever climbs, every `low` stays equal to its `disc`, and A is
caught by the rule for the root. In **Two-connected: nothing to cut** every `low` falls to 1.

## Cost

One depth-first search: every node is visited once and every edge is examined from both
ends, `O(V + E)` time. The two arrays and the recursion take `O(V)` space. Removing each
edge and each node in turn and searching again would cost `O((V + E)²)`.

## Pitfalls

- **Skipping the parent.** The edge back to the parent is the tree edge itself, not a way
  round it. Counting it would make every `low` fall and hide every bridge. Skip that one
  edge only: if the graph can have two parallel edges between the same pair, the second is a
  real way back, so skip by edge, not by node.
- **`low[v]` or `disc[v]`?** Across an edge back to an ancestor `v`, use `disc[v]`. After
  returning from a child `v`, use `low[v]`. Using `low` in both places still finds bridges
  but can miss cut vertices.
- **`>` and `>=`.** The bridge test is strict and the cut vertex test is not. Swapping them
  reports the bow tie wrongly.
- **Forgetting the root's own rule**, which reports the starting node of every search as a
  cut vertex.
- **Disconnected graphs.** Start a new search from every node not yet discovered, as here.
- **Deep recursion.** A long path recurses once per node. Large graphs need an explicit
  stack.

## In practice

The method is due to Hopcroft and Tarjan, from the early 1970s. Network engineers use it
to find the links and routers whose failure would partition a network, and the same
question is asked of power grids, road networks and the dependency graphs of services. The
pieces left after cutting at the bridges are the 2-edge-connected components; cutting at the
articulation points gives the biconnected components, which are the building blocks for
planarity testing and for reliable routing. The `disc` and `low` numbers are the same
device that finds strongly connected components in a directed graph in a single pass.
