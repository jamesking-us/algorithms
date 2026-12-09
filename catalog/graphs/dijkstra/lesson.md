## The idea

Keep a tentative cost for every node: the cheapest route found so far. Repeatedly take the
unsettled node with the smallest tentative cost, declare it **settled** (green), and see
whether going through it gives any neighbour a cheaper route. If it does, lower that
neighbour's cost and remember the edge used.

A priority queue hands over the cheapest candidate each time. The blue edges are the
shortest-path tree as it stands; watch them get replaced when a cheaper route turns up.

## Why it works

When a node is taken from the queue, its cost is already final. Any other route to it would
have to leave the settled region through some other unsettled node, and that node's cost is
at least as large, with more non-negative edges still to add.

That argument needs every edge weight to be **non-negative**. One negative edge can make a
"settled" node cheaper after the fact, and the algorithm never looks back.

## Cost

With a binary heap: each edge can add one entry to the queue and each entry costs `O(log V)`
to add or remove, giving `O((V + E) log V)`.

This implementation pushes a new entry every time a cost improves and skips stale entries
when they surface. That is simpler than changing priorities in place and is what most
production code does.

## Pitfalls

- **Negative weights.** Use Bellman-Ford instead.
- **Forgetting the stale check.** Without `if done[u]: continue` nodes are processed more
  than once.
- **Stopping early.** If only one destination matters, stop when it is settled, not when it
  is first discovered.
- **Unweighted graphs.** Breadth-first search gives the same answer with a plain queue.

## In practice

Road navigation, network routing (OSPF) and game pathfinding all start here. Add an estimate
of the remaining distance to each priority and Dijkstra becomes A*. Choose the **direct road**
input to see a single expensive edge lose to a three-hop route.
