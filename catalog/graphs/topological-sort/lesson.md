## The idea

Read an edge A → B as "A must come before B": a prerequisite, a build dependency. A
**topological order** lines up all the nodes so that every edge points forward.

Kahn's algorithm builds the order from the front. The number beside each node is its
**in-degree**: how many of the nodes it depends on have not been placed yet. A node whose
number is 0 is ready; it turns yellow and waits in the `ready` queue. Take a ready node, add
it to `order` (green), and tell everything that depends on it: each outgoing edge lowers the
number at its far end by one. Any node that drops to 0 becomes ready in turn.

## Why it works

The number beside an unplaced node always equals the number of edges that arrive from other
unplaced nodes. A node is placed only when that number is 0, so everything it depends on is
already in the order, and every edge points forward.

Nothing gets stuck unless there is a cycle. If every unplaced node still had an edge arriving
from another unplaced node, you could walk backwards along such edges for ever, and in a
finite graph that walk must come round to a node it has already seen. So a graph without
cycles always has a ready node, and the order grows until it holds every node.

## Cost

Counting the in-degrees is one pass over the edges. After that every node enters the queue
once and every edge is examined once, when the node at its tail is placed: `O(V + E)` time.
The numbers, the queue and the order take `O(V)` space.

## Pitfalls

- **Cycles.** Pick the **A cycle blocks the order** input. The queue runs dry with four nodes
  left: B, C and D wait on each other, and E, which is not on the cycle, waits for D with
  its number stuck at 1. Always compare the length of the order with the number of nodes.
- **More than one answer.** In the **Several starting points** input four nodes are ready at
  once, and any of them could go first. The queue gives one valid order; a stack or a
  priority queue would give another. Do not test for one particular order.
- **Undirected graphs.** Without directions there is no "before", so no topological order.

## In practice

Build tools, package managers and spreadsheets use a topological order to decide what to
compile, install or recalculate first, and report a cycle as an error. Replace the queue with
a priority queue to get the alphabetically first order. Handling nodes in topological order
also gives shortest and longest paths in an acyclic graph in a single pass, which is how
project schedules find their critical path. Depth-first search offers a second method: list
the nodes as their calls return, then reverse the list.
