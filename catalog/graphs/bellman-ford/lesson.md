## The idea

Keep a tentative cost for every node, as Dijkstra's algorithm does: the number beside it.
To **relax** an edge u → v is to ask whether reaching v through u is cheaper than the best
known so far, and if so to lower v's cost and remember the edge (blue).

Bellman-Ford makes no attempt to relax edges in a clever order. It relaxes every edge, in the
order they are listed, and then does it all again. `pass` counts the rounds. When a whole
pass changes nothing, the costs are final and the reached nodes turn green.

## Why it works

After pass k, every node's cost is at most the cost of the cheapest route to it that uses k
edges or fewer. Pass 1 gets the one-edge routes right; each later pass can extend every route
by one more edge, because it relaxes every edge. And a cost is never too low: it is always
the cost of some real route from the source.

Without negative cycles a cheapest route never visits a node twice, so it has at most V − 1
edges and V − 1 passes are enough. That turns pass V into a test. If something still improves
there, a route with V or more edges beats every shorter one, which can only happen by going
round a cycle whose weights add up to less than zero. Going round again is cheaper still, so
no cheapest route exists. The cycle is drawn in red.

## Cost

Up to V passes over E edges: `O(VE)` time, `O(V)` space. The early exit helps a lot when the
edges happen to be listed in a good order. Pick **Edges listed in the worst order** to see the
opposite: the edges of a path are listed back to front, so each pass pushes the costs only
one edge further, and five passes are needed for a route of five edges.

## Pitfalls

- **Negative cycles.** In the **Negative cycle** input A → B → C → A adds up to −2. Watch the
  numbers at A, B and C fall by 2 in every pass and drag D and E down with them. Pass 6
  proves it. After that the numbers mean nothing.
- **Skipping the test.** Stopping after V − 1 passes without checking once more returns
  wrong costs with no warning.
- **Infinity.** An unreached node has no cost yet. If "infinity" is a large integer, adding a
  negative weight to it produces something smaller and the comparison goes wrong. Skip edges
  whose tail has not been reached.
- **Undirected graphs.** An undirected edge with a negative weight is a negative cycle all by
  itself: go across and back. This implementation reads each edge as one-way.

## In practice

Use Dijkstra's algorithm when no weight is negative: it is much faster. Pick **A negative edge
changes the answer** to see why it cannot be used here. The Dijkstra implementation in this
guide would settle A at cost 4, find the cheaper way round through B (6 − 3 = 3) too late,
and report C, D and T each 1 too high. Bellman-Ford corrects A in pass 2 and lets the
correction spread. The same idea runs distance-vector routing protocols, where each router
relaxes using its neighbours' tables, and a negative cycle in a graph of exchange rates is a
way to make money by trading in a circle.
