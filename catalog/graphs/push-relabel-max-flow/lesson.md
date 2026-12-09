## The idea

Edmonds-Karp and Dinic's algorithm keep a legal flow at all times and improve it along whole
paths from the source to the sink. Push-relabel (Goldberg and Tarjan, 1986) turns this
around. It starts by sending as much as can possibly leave the source, more than the network
can carry, and lets the surplus work its way forward one edge at a time. Whatever cannot
reach the sink is eventually sent back to the source. Until the very end the flow is only a
**preflow**: a node may receive more than it passes on, and the difference is its
**excess**.

To keep the surplus from sloshing back and forth for ever, every node has a **height**. Flow
may only be pushed downhill, and only by exactly one step: from u to v when u is one higher
than v. The source starts at height n, the number of nodes, and everything else at 0. When a
node has excess but no neighbour one step below it with room to spare, it is **relabelled**:
raised to one more than its lowest neighbour that it can still send to. Then it can push again.

On screen each edge is labelled with its flow and capacity, such as `6/8`, and coloured as in
Edmonds-Karp: blue while it carries flow and has room, grey when full. The number beside each
node is its height; the **nodes** table shows heights and excesses together. The queue
**active** holds the nodes with excess, which are yellow; the node being worked on is orange.
The run starts by raising the source to n and filling every edge out of it. Then the first
active node is taken from the queue and **discharged**: it looks along its edges in turn,
pulsing each one it could use, pushes down any that is one step lower, and relabels when it
has looked at all of them. Every node that receives excess joins the back of the queue. This
first-in, first-out order is one standard choice among several.

Pushing along an edge backwards cancels flow on it, as in Edmonds-Karp. A push back into the
source is the same: it returns surplus that never had anywhere to go. In **One narrow edge:
most of the flood goes back**, the source sends 15 units out at once, but only 3 can cross
from M to N. A and B are raised above the source (height 9 against 8) and their surplus flows
home; the edges out of the source end with 3 units between them. In **The textbook
network** A is raised above the source too, and sends 4 of its 16 units back. In **A network where nothing goes back**
everything that leaves the source reaches the sink and no node is raised above height 2.

## Why it works

Three invariants hold throughout.

- The flow on every edge stays between 0 and its capacity, and every node except the source
  has non-negative excess.
- **The heights are valid.** Whenever an edge has room from u to v, forwards or backwards,
  height(u) ≤ height(v) + 1. A push only uses an edge going down by exactly one; a relabel
  raises u only as far as one above its lowest neighbour it can send to; and a push can only
  open room in the reverse direction, from v up to u, which goes uphill.
- **A node with excess can always send some of it back to the source**, along edges with
  room. Excess arrived along some path from the source, and cancelling that path is always
  possible.

Valid heights rule out any path with room from the source to the sink. Such a path has at most
n − 1 edges, and along it the height can drop by at most 1 per edge, so it could fall from n
to at most 1, never to the sink's 0. When no node has excess left, the preflow is an ordinary
flow, and a flow with no augmenting path is maximum: the argument of Edmonds-Karp applies.

The end of each animation shows the matching cut. Some height between 1 and n − 1 is held by
no node, since there are only n − 2 nodes besides the source and sink. No edge with room
crosses such a gap from above, because that would be a drop of 2 or more. So the nodes above
the gap, turned blue, form the source's side of a cut whose edges out are full and whose edges
in are empty, and `cut capacity` equals `total flow`. In **The textbook network** it is the
same cut Edmonds-Karp finds: A → C, D → C and D → T, 12 + 7 + 4 = 23.

The invariant about returning excess also bounds the heights: a node with excess is never
more than n − 1 above the source, so no height exceeds 2n − 1. That makes the number of
relabels at most 2n² in total, and the number of pushes is bounded in terms of it.

## Cost

The generic method, with active nodes taken in any order, makes O(V² · E) pushes. Taking them
first in, first out, as here, gives O(V³), and taking the highest active node first gives
O(V² · √E). Each push and each look at an edge costs O(1), so these are the running times.
Space is O(V + E).

On small examples like these, push-relabel does more visible work than Edmonds-Karp: compare
the event counts of **The textbook network** in the two topics. Its advantage shows on large,
dense networks, where it is usually the fastest of the classical methods, especially with
two practical improvements: a **gap** check (when some height empties, every node above it
can be raised to n at once, since it can only send back to the source) and periodic **global
relabelling** (recomputing every height exactly by a backward breadth-first search from the
sink).

## Pitfalls

- **Pushing to any lower neighbour.** The rule is exactly one step down. Allowing larger drops
  breaks the proof that no path with room reaches the sink, and the algorithm can stop with a
  flow that is not maximum.
- **Relabelling too eagerly.** Relabel only when no edge out has room to a node one step
  lower. Raising a node that could still push wastes work and loses the bounds.
- **Forgetting the backward edges.** As in every residual-network method, an edge carrying
  flow has room from its head to its tail. Without it, surplus can be stranded with no way back
  to the source.
- **Treating the source and sink as active.** They never discharge. The sink keeps what it
  receives, and the source's excess is just minus what it has sent.
- **Reading the flow too early.** Before the last discharge the flow is only a preflow and may
  break conservation at some nodes.

## In practice

Push-relabel and its refinements are the workhorses for large maximum flow and minimum cut
problems: image segmentation by graph cuts, network reliability, scheduling and the many
matching problems that reduce to flow. Highest-label selection with gap and global relabelling
heuristics is the usual implementation, and Boost's `push_relabel_max_flow` is one example.
The pseudoflow and Boykov-Kolmogorov algorithms are faster still on some vision problems.
The idea of locally pushing surplus downhill also carries over to minimum-cost flow, in the
cost-scaling algorithms. Edmonds-Karp remains the easier one to explain; Dinic's algorithm sits
between the two.
