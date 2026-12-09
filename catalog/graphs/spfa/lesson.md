## The idea

Bellman-Ford relaxes every edge in every pass, even edges whose tail has not changed since
the last time, which cannot improve anything. The Shortest Path Faster Algorithm (SPFA) only
relaxes the edges out of nodes whose cost has just gone down. Those nodes wait in a **queue**
(yellow). The node at the front is taken out (orange), every edge out of it is relaxed, and
any node that gets cheaper joins the back of the queue unless it is already waiting. When the
queue is empty, the costs are final and the reached nodes turn green.

The number beside each node is its cost so far, and the blue edge into it is the edge that
set that cost. The `hops` table below the graph counts the edges of that route, and
`relaxations` counts how often a cost went down.

## Why it works

A cost is always the cost of a real route from the source, so it is never too low. After a
node leaves the queue, every edge out of it is satisfied: following the edge does not lead to
a cheaper cost at its head. An edge can only stop being satisfied when its tail gets cheaper,
and then the tail goes back into the queue. So when the queue is empty every edge is
satisfied, and costs that satisfy every edge cannot be beaten by any route: follow the route
edge by edge and its cost never drops below the cost of the node it has reached.

If a cycle of negative weight can be reached, the queue never empties, so the algorithm needs
a test. The test here is the `hops` table. Each step along the route recorded for a node made
a cost strictly lower when it was taken. A route with as many edges as the graph has nodes
visits some node twice, and the second arrival made that node cheaper than the first, so the
loop in between weighs less than zero. The cycle is then drawn in red.

## Cost

The worst case is the same as Bellman-Ford's, `O(VE)`, since every node can enter the queue
up to V − 1 times. On many graphs it is much faster. On the three inputs shared with the
Bellman-Ford topic it inspects 12, 9 and 8 edges where Bellman-Ford inspects 40, 37 and 36.
**Edges listed in Bellman-Ford's worst order** costs SPFA nothing extra, because the queue,
not the order of the edge list, decides what is relaxed next. The queue and two flags per node
take `O(V)` space.

## Pitfalls

- **Bad orders still exist.** **The queue order that makes SPFA slow** sends S's most
  expensive edges first. D, C and B join the queue before the cheap chain through A reaches
  them, and every improvement along the chain sends the nodes behind it round again: F's cost
  goes 11, 9, 7, 6. That is 18 relaxations for 6 nodes. Bellman-Ford, going through the same
  edge list in order, gets every cost right in its first pass with 9.
- **Negative cycles.** In **Negative cycle** A → B → C → A weighs −2. The costs of A, B and C
  keep falling, and when the route to C reaches 6 edges in a graph of 6 nodes the search
  stops. Counting how often a node has entered the queue also works, but usually fires later.
- **Queueing a node twice.** Without the check for nodes already waiting, the queue can grow
  far beyond V and the same work is repeated.
- **Infinity.** Skip edges out of unreached nodes; adding a negative weight to a large integer
  standing for infinity produces a misleading finite cost.

## In practice

SPFA is popular in programming contests because it is short and usually fast, but test data
can be built to force its worst case, and then it is no better than Bellman-Ford. With no
negative weights, use Dijkstra's algorithm, whose running time is guaranteed. Pick **A
negative edge changes the answer**: as in the Bellman-Ford topic, Dijkstra's algorithm would
settle A at cost 4 too early, while SPFA lowers A to 3 when B is taken from the queue and lets
the correction spread. The idea of only revisiting what changed is the same one that drives
distance-vector routing, where a router sends updates only when its own table changes.
