## The idea

Dijkstra's algorithm has to work out, as it goes, which node to settle next. In a directed
graph with no cycles (a **DAG**) that question has an answer before the search starts: if
every edge points forward in some order of the nodes, then by the time we reach a node,
every edge that can lead into it has already been looked at.

So the algorithm has two parts.

1. **Put the nodes in topological order.** This is Kahn's algorithm: a node joins the
   `ready` queue once everything pointing at it has been placed, and leaves it for the
   `order` list. Placed nodes turn blue. In **Eight nodes, cheapest routes** the order is
   A, C, B, D, F, E, G, H.
2. **Relax every edge once, in that order.** Walk along `order`. For the node in hand
   (orange), try each outgoing edge: if going through this node gives the far end a cheaper
   cost than the number beside it, write the new cost there and make this edge its tree
   edge (light blue). Then the node is final (green).

Watch B in **Eight nodes, cheapest routes**: A first offers it 4, and then C, which comes
before B in the order, offers 2 + 1 = 3. The edge A → B goes back to plain and C → B takes
its place. When the walk reaches B, its cost can no longer change.

## Why it works

Take any node v and a cheapest route to it, s → … → u → v. Every edge on that route points
forward, so u comes before v in the order, and so does every node before u. By induction
the cost of u is already correct when u is processed, and relaxing u → v then gives v its
correct cost. Nothing processed later can point back at v.

The argument never asks whether a weight is positive. That is the point of
**Negative weights, and a node before the source**, the example from Cormen et al.:
X → Y costs −1 and Y → Z costs −2, and Z ends at 3 by S → X → Y → Z (6 − 1 − 2), cheaper
than the 4 it was first offered through T. Dijkstra would settle Z at 4 before it ever
looked at X; the topological order cannot be fooled.

R comes before the source S in the order. Nothing can reach R from S, so when the walk
gets to R its cost is still infinite and it is greyed out without being expanded. Any node
the source cannot reach is treated the same way, wherever it sits in the order.

**Longest paths.** Flip the comparison, start every cost at minus infinity, and the same
pass finds the *longest* route to every node. In **The same eight nodes, longest routes**,
H ends at 21 by A → C → D → E → H (2 + 8 + 2 + 9), where the cheapest route cost 13. In a
general graph the longest simple path is NP-hard: a route must not visit a node twice, and
keeping track of that is what makes it hard. Without cycles no route can repeat a node, so
the problem is as easy as the shortest one. The critical path method for scheduling
projects is exactly this calculation.

## Cost

The topological sort takes `O(V + E)`: each node is queued once and each edge inspected
once. The relaxation pass inspects every edge once more. The total is **O(V + E)**, with
no priority queue and no logarithm: faster than Dijkstra and far faster than Bellman-Ford's
`O(V · E)`, the other algorithm that copes with negative weights. Space is `O(V)` for the
costs, parents, in-degrees and the order.

## Pitfalls

- **A cycle.** The method needs a DAG. If Kahn's algorithm places fewer than V nodes,
  there is a cycle and the answer is undefined (with negative weights it may be minus
  infinity).
- **Starting the pass at the source.** Nodes before the source in the order are
  unreachable and harmless, but the pass must still go over every node after it, not stop
  early.
- **Adding to infinity.** An unreachable node must be skipped, not relaxed: infinity plus
  a negative weight is still infinity in floating point, but with integer sentinels it
  overflows or, worse, looks like a real cost.
- **Longest with the wrong start.** For longest routes the unreached value must be minus
  infinity; starting at 0 would let any node claim a route from nowhere.

## In practice

Shortest and longest paths in DAGs are everywhere once you look for them: the critical
path of a project, the latest arrival time through a combinational circuit in static timing
analysis, the best segmentation in a word lattice, and every dynamic program whose
subproblems form a DAG (which is most of them). Build systems and spreadsheet recalculation
use the same topological pass to propagate values. When the graph is known to be acyclic,
this is the algorithm to reach for before Dijkstra.
