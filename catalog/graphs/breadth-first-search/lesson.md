## The idea

Start at the source. Visit everything one edge away, then everything two edges away, and so
on. A **queue** makes this happen without any bookkeeping about layers: newly discovered
nodes join the back, and the next node to process always comes from the front, so nearer
nodes are always handled before farther ones.

The number beside each node is its distance from the source, counted in edges. Yellow nodes
are waiting in the queue; blue ones are finished.

## Why it works

At every moment the queue holds nodes in non-decreasing order of distance, and those
distances differ by at most one. So when a node is first discovered, no shorter route to it
can turn up later: any shorter route would have gone through a node that was dequeued
earlier, which would already have discovered it.

That is why a node's distance is written once, on discovery, and never revised.

## Cost

Every node enters the queue at most once, and every edge is examined once from each end:
`O(V + E)` time. The queue and the distance table take `O(V)` space.

## Pitfalls

- **Mark on discovery, not on removal.** If a node is only marked when it leaves the queue,
  it can be added many times first.
- **Unweighted edges only.** Breadth-first search counts edges. If edges have different
  costs, use Dijkstra's algorithm.
- **Unreachable nodes.** Pick the **Disconnected graph** input: the search ends with part of
  the graph untouched. To cover a whole graph, restart from every unvisited node.

## In practice

The blue edges form a shortest-path tree; store each node's parent to read off actual paths.
The same loop finds connected components, tests whether a graph is bipartite, crawls the web
level by level, and solves puzzles where every move costs the same. Swap the queue for a
stack and it becomes depth-first search.
