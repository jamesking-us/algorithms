## The idea

The problem is the one Edmonds-Karp solves: every edge of a
directed graph has a capacity, and the question is how much can travel from the source to
the sink at once. Edmonds-Karp runs a breadth-first search, pushes flow along the one
shortest path it found, and throws the search away. Dinic's algorithm keeps the search and
uses it for every shortest path there is.

It works in **phases**. A phase begins with a breadth-first search from the source over
the edges that still have room. The search gives each node its **level**: the number of
edges on a shortest such route from the source. On screen the level is the number beside
the node. Only edges that go from one level to the next can lie on a shortest path to the
sink, and those edges form the **level graph**.

The rest of the phase is a depth-first search in the level graph. It walks from the source,
always stepping to a node one level higher, and the edges it is standing on turn orange.
The call stack shows each `send` with its `limit`, the most that can still get through
given the edges behind it. When the walk reaches the sink, `bottleneck` is that amount; the
calls return one by one, each adding the amount to its edge's `flow` in the table, and each
edge takes the colour of its new condition: blue if it carries flow and has room for more,
grey if it is full. Then the search starts again from the source, in the same level graph,
until no walk gets through. What has been sent by then is a **blocking flow**: every
shortest path now has a full edge on it. The next phase measures the levels again.

Two things keep the depth-first search cheap. Each node keeps a **pointer** to the next of
its edges worth trying. When a walk comes back from an edge empty-handed, the pointer moves
past that edge and never returns to it during the phase. And a node from which nothing more
can be sent is ruled out for the rest of the phase and turns grey. In
**A dead end the pointer skips** the first walk goes S → A → X. X has room on its edge to
B, but B is at level 1 and X at level 2, so the edge is not in the level graph and X is a
dead end. The walk backs out, A's pointer moves on to A → C, and the later walks through A
start from where the pointer stands without looking at X again. In the second phase the
levels have changed: B is now at level 3, and the only path left runs through X.

As in Edmonds-Karp, an edge that carries flow offers room in the opposite direction, and
using it takes flow off the edge. **Unit capacities: a matching** shows this in its second
phase, where the path cancels the flow on two edges and the notes say so.

## Why it works

The algorithm stops when the breadth-first search cannot reach the sink. That is the same
stopping condition as Edmonds-Karp, and the same argument applies: the nodes the last
search reached form the source's side of a cut, every edge leaving that side is full, every
edge entering it is empty, so the flow equals the capacity of the cut and neither can be
improved. The final steps show it: the nodes that still have a level turn blue, the edges
crossing the cut turn pink, and `cut capacity` equals `total flow`.

What is new is the bound on the number of phases. After a blocking flow, every path of the
old shortest length has a full edge. Pushing flow creates new room only backwards along the
edges used, from a higher level to a lower one, and a path that uses such an edge is at
least two edges longer than the old shortest paths. So the sink's level rises with every
phase. In **The textbook network** it is 3 in the first phase and 4 in the second. A level
can never reach the number of nodes, so there are at most V − 1 phases.

## Cost

A phase costs one breadth-first search, O(E), plus the depth-first searches. A walk either
reaches the sink, which takes at most V steps and fills at least one edge of the level
graph, or it backs out of an edge, which moves a pointer forwards for good. There are at
most E fillings and E pointer moves in a phase, so a phase costs O(V · E), and the whole
algorithm **O(V² · E)** against O(V · E²) for Edmonds-Karp. Without the pointers a phase
could re-explore the same dead ends for every path, and the bound would be lost.

The saving is in searches. **One phase sends three paths** needs two breadth-first
searches: one that finds levels for all three paths and one that fails. Edmonds-Karp on the
same network needs four, one per path and one that fails. On
**The textbook network** it is three searches against four for the same three paths; the
gap widens as networks grow, because the number of phases is bounded by V and the number
of paths only by V · E.

When every capacity is 1 the bounds are much better: O(E · √E) in general, and
O(E · √V) on the network of a bipartite matching problem, where the algorithm is the same
as Hopcroft-Karp. In **Unit capacities: a matching** the
middle edges are the pairs that can be matched, and the three units of flow are a matching
of all three.

Space is O(V + E): the flow on each edge, and a level and a pointer for each node.

## Pitfalls

- **Forgetting the pointers.** A depth-first search that starts each node's edge list from
  the beginning on every visit is still correct, and can take exponential time on a network
  with many dead ends.
- **Resetting the pointers at the wrong time.** They go back to the first edge once per
  phase, when the levels are recomputed. Resetting them after every path gives the slow
  version again; never resetting them makes later phases skip edges they need.
- **Advancing the pointer after a success.** When an edge carries a path it may still have
  room for the next one, so the pointer stays where it is. It moves only when the edge has
  just been found useless.
- **Using any edge with room.** The walk must go from level k to level k + 1 exactly. An
  edge to the same or a lower level has room and still does not belong in this phase, as
  X → B shows.
- **Letting the search run on past the sink.** Nodes as far away as the sink, or farther,
  cannot be on a shortest path to it. This version stops the breadth-first search when the
  sink gets its level; the last search, which never finds the sink, runs to the end, and
  the cut is read from it.
- **Deep recursion.** The depth-first search can be V calls deep. On large networks write
  it with an explicit stack.

## In practice

Yefim Dinitz published the algorithm in 1970, two years before Edmonds and Karp's paper.
The spelling "Dinic" comes from the English translation of his article.

It is the usual choice when a maximum flow has to be written by hand: it is short, and on the
networks that come up in practice it finishes in far fewer phases than the bound allows.
Matching, edge-disjoint paths, project selection and image segmentation by minimum cut are all
solved this way. With dynamic trees the bound improves to O(V · E · log V), and with capacity
scaling to O(V · E · log U), where U is the largest capacity, at the price of more code.

Libraries usually offer a push-relabel method as well, which keeps no paths at all and is
often faster on large dense networks, and the Boykov-Kolmogorov algorithm for the grid-like
networks of computer vision. Dinic's phases also survive in newer work: the idea of
sending a blocking flow through a layered graph is the core of Hopcroft-Karp and of several
later flow algorithms.
