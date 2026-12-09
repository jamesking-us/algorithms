## The idea

A flow network is a directed graph in which every edge has a **capacity**: the most that
can pass along it per unit of time, whether that is water, traffic or packets. One node,
the **source**, produces flow and another, the **sink**, absorbs it. Every other node must
pass on exactly what it receives. The question is how much can travel from the source to
the sink at once.

The method is to find a path from the source to the sink on which every edge still has
room, push as much along it as its tightest edge allows, and repeat until there is no
such path. The tightest edge's spare room is the path's **bottleneck**. Edmonds-Karp makes
one specific choice: it always takes a path with the fewest edges, which a breadth-first
search finds.

On screen the number on each edge is its capacity, which never changes. The table has a
column for every edge: `limit` repeats its capacity and `flow` is what it carries now.
Each round begins with the search pulsing along the edges it uses to reach new nodes. The
path it finds turns orange, and `bottleneck` shows how much it will carry. Then the flow
row is updated edge by edge, and each edge takes the colour of its new condition: blue if
it carries some flow and has room for more, grey if it is full. The sink is pink
throughout.

There is one twist, and it is what makes the method correct. An edge that carries flow
offers room in the *opposite* direction: sending 3 units backwards along an edge that
carries 4 means taking 3 of those units off it and sending them another way.
**A first path that has to be partly undone** needs this. Its first path, S → A → D → T,
fills D → T. The only other edge into T comes from C, and C can only be reached from A.
The 3 units that B can still deliver arrive at D, and from D the only way to A is
backwards along A → D. The note marks the moment, and the table shows the flow on A → D
drop from 4 to 1. Nothing actually travels backwards. A sends 3 of its 4 units to C
instead of D, and D receives 3 from B in their place.

## Why it works

Split the nodes into two groups with the source in one and the sink in the other. Such a
split is a **cut**, and its capacity is the total capacity of the edges going from the
source's group to the sink's. All flow has to cross from one group to the other, so no
flow can be larger than the capacity of any cut.

When the search fails to reach the sink, take the nodes it did reach as the source's
group; they turn blue at the end of each animation. Every edge leaving that group must be
full, or the search would have crossed it. Every edge entering it must be empty, or the
search would have crossed it backwards. So the flow across the cut equals the cut's
capacity exactly. A flow that equals the capacity of some cut cannot be beaten, and that
cut cannot be undercut: the flow is a maximum and the cut is a minimum. This is the
max-flow min-cut theorem, and the final step shows both halves: the cut's edges turn pink
and `cut capacity` matches `total flow`. In **The textbook network** the cut is A → C,
D → C and D → T: 12 + 7 + 4 = 23. In **One narrow edge in the middle** it is the single
edge M → N, and one path is enough to fill it.

The argument also shows why backward steps are necessary. Without them the search can
stop while some edge into the source's group still carries flow, and then the flow falls
short of the cut.

Termination needs a separate argument. With whole-number capacities each path adds at
least 1, so the loop ends, but that bound depends on the size of the capacities. Taking
shortest paths gives a bound that does not. The distance from the source to any node,
counted in edges with room, never decreases as flow is pushed. Each path fills at least
one edge, and before that edge can be the tightest on a later path, flow must first be
sent back along it, by which time its tail is at least two steps further from the source.
An edge can therefore be the tightest only about V/2 times in each direction, which caps
the number of paths at O(V · E).

## Cost

Each search is a breadth-first search, O(E) on a connected network. With at most O(V · E)
paths the total is O(V · E²), whatever the capacities are. The best case is a single path
that fills a cut by itself, as in **One narrow edge in the middle**: two searches, one to
find it and one to confirm that nothing is left.

Compare this with choosing paths arbitrarily, which is the Ford-Fulkerson method in
general. Its bound is O(E · F), where F is the value of the maximum flow, and the bound is
reached: there is a four-node network on which an unlucky choice of paths adds one unit
per round, a million rounds for a flow of a million. With irrational capacities an
unlucky choice may never terminate at all. Breadth-first search removes both problems.

Space is O(V + E): the flow on each edge and the search's queue and predecessor table.

## Pitfalls

- **Leaving out the backward direction.** A search that only follows edges forwards finds
  a flow that cannot be extended forwards, which is not the same as a maximum. On
  **A first path that has to be partly undone** it would stop at 4 instead of 7.
- **Getting the backward amount wrong.** Going forwards the room is capacity minus flow.
  Going backwards it is the flow on the edge, not its capacity.
- **Two edges between the same pair of nodes.** A matrix of capacities indexed by the two
  ends merges an edge with its opposite, or with a parallel edge, and gives wrong answers
  unless they are combined deliberately. Storing flow per edge, as here, avoids the
  question.
- **Depth-first search in place of breadth-first.** The result is still a maximum flow,
  but the O(V · E²) bound is lost and the running time depends on the capacities again.
- **Reading the cut from the wrong search.** The source's side is what the *last, failed*
  search reached using edges with room in either direction. It is not the set of nodes
  that carry flow.
- **Overflow.** The total can exceed any single capacity many times over. Use a wide
  enough integer for it.

## In practice

Maximum flow is rarely about pipes. Bipartite matching is a flow problem with all
capacities 1. So are the number of edge-disjoint paths between two nodes, the cheapest
set of links whose failure disconnects them, image segmentation, project selection with
prerequisites, and deciding whether a team has been eliminated from a league. In most of
these the minimum cut is the answer wanted, and it comes free with the flow.

Edmonds-Karp is the version to learn and a reasonable one to write when the network is
small. Dinic's algorithm keeps the same idea, a breadth-first search for distances, and
pushes many shortest paths per search, giving O(V² · E) and much better behaviour in
practice; on a bipartite matching network it amounts to the Hopcroft-Karp algorithm.
Push-relabel methods are usually the fastest on large dense networks. Libraries tend to
offer several of these. When each unit of flow also has a price, the problem becomes
minimum-cost flow, which uses the same residual-graph reasoning with shortest paths by
cost.
