## The idea

Start at the source and keep walking: go to the first neighbour that has not been seen yet,
then to that node's first unseen neighbour, and so on, as deep as the graph allows. Only when
a node has no unseen neighbour left does the search back up one step and try the next
neighbour there.

Recursion does the bookkeeping. Each call to `visit` handles one node, and the **call stack**
always holds the route from the source to the node being worked on: the same nodes that are
orange in the graph. A node turns blue when its call returns. The number beside each node is
its place in the order of discovery, which is also what the `order` list collects.

## Why it works

A node turns blue only after every one of its edges has been examined, and each of those
edges leads to a node that was already visited or is visited on the spot. So no edge ever
leads from a blue node to an unvisited one.

When the search ends, every visited node is blue. No edge leaves the visited set, so the set
contains everything that can be reached from the source. And because a node is marked the
moment it is entered, no node is entered twice, so the recursion must end.

## Cost

`visit` runs once for each reachable node, and each edge is examined once from each end
(once in a directed graph): `O(V + E)` time. The visited marks take `O(V)` space, and so can
the call stack: in the **Network of 10 nodes** input it holds all ten nodes before the first
call returns.

## Pitfalls

- **Mark on entry.** If a node is only marked after its neighbours have been explored, a
  cycle sends the search round and round forever.
- **Deep recursion.** The recursion can be as deep as the graph has nodes. A long chain
  overflows the call stack in most languages; an explicit stack avoids that.
- **Not the shortest route.** In the network input J is reached along a route of six edges.
  Breadth-first search finds one of four.
- **Unreachable nodes.** In the **Directed graph with an unreachable node** input H has edges
  into the visited part but nothing leads to H, so it is never visited. To cover a whole
  graph, start again from every node that is still unvisited.

## In practice

On the **Binary tree** input the order is exactly a pre-order traversal. The same recursion
is the skeleton of cycle detection, topological sorting and strongly connected components,
and of backtracking searches that solve mazes and puzzles. Play the same network in
breadth-first search to compare: there the numbers are distances and the search spreads out
in layers; here it threads one long path and unwinds it.
