## The idea

Split the nodes of an undirected weighted graph into two non-empty groups so that the edges
running between the groups weigh as little as possible in total. That total is the graph's
**minimum cut**: how much must be removed to disconnect it, or how weakly its two least
connected parts hang together. Unlike the minimum cut that comes out of a maximum flow, there
is no source or sink here; any split counts.

One could run a maximum flow between a fixed node and every other node, n − 1 flows in all.
Stoer and Wagner (1997) found a much simpler method that uses no flow at all. It works in
**phases**. Each phase lists the nodes in a special order and ends by **merging** the last two
nodes of the list into one. After n − 1 phases one node is left, and the answer is the
lightest of the cuts the phases found along the way.

The order is the **maximum adjacency order**. Start from any node. Then, again and again, add
the node joined most heavily to the nodes added so far, counting the total weight of its
edges into them. The weight joining the *last* node to all the others is the **cut of the
phase**: the cut that puts that node, alone, on one side.

On screen the number beside each node during a phase is how heavily it is joined to the nodes
already added; they turn blue as they join. When the phase ends, the last two nodes added turn
pink. The note names the cut of the phase,
`cut of the phase` gives its weight and `best cut` the lightest so far. Then the last node is
merged into the second-last: it greys out, and from then on it is part of that node. Nodes
cannot vanish from the picture, so the merge shows on the edges instead. An edge from the
merged node to a third node now counts for the surviving node. If the surviving node already
had an edge to that third node, its weight grows by the merged edge's weight, and the merged
edge greys out; otherwise the merged node's edge stays and carries the connection. The edge
between the two merged nodes greys out too, since no cut can separate them any more.

In **The example from Stoer and Wagner's paper** the phases' cuts weigh 5, 7, 7, 4, 8, 7 and 5.
The fourth phase finds the cut that puts 3, 4, 7 and 8, by then merged into one node, against
the rest, and its weight of 4 is the answer. In **Two clusters joined by light edges** the
answer, D, E and F against A, B and C, appears in the third phase. In **A single node is the
lightest cut** it is E alone, found in the very first phase. At the end the original weights
come back and the cut's edges turn pink.

## Why it works

The heart of the method is one lemma: **the cut of the phase is a minimum cut between its last
two nodes s and t**, that is, the lightest cut among those that put s and t on different
sides.

Given that, the rest follows. Take a minimum cut of the whole graph. Either it separates s
from t, in which case the cut of the phase is at least as light, or it puts them on the same
side, in which case merging them loses nothing: the minimum cut is still there in the merged
graph. So the best cut over all phases is a minimum cut. Merging is also why a node on screen
can stand for a whole group, and why a cut of the phase can contain several original nodes.

The lemma itself is proved by comparing, for each node v in the order, the weight joining v to
the nodes before it with the weight of the edges of a given s–t cut C among the nodes up to v.
Whenever v is on the other side of C from the node just before it, the maximum adjacency choice
guarantees the first is at most the second, and an induction along the order carries this to
v = t, where the first quantity is the cut of the phase and the second is the weight of C. The
argument is short but needs care; the paper's version is a page long.

## Cost

A phase adds every remaining node once and, for each, updates the joining weights of its
neighbours. With an array, as here, picking the most heavily joined node takes O(V), so a phase
costs O(V²) and all n − 1 phases O(V³). With a priority queue that supports increasing a key, a
phase costs O(E + V log V) with a Fibonacci heap, for O(V · E + V² log V) in all. Space is
O(V²) for the matrix of merged weights.

## Pitfalls

- **Taking the phase's cut as the answer.** Each phase finds a minimum cut only between its
  own last two nodes. The answer is the lightest over all phases, and it may come from any of
  them.
- **Merging the wrong pair.** It is the last two nodes added that are merged, not the two
  joined by the heaviest edge.
- **Forgetting to combine parallel edges.** After a merge, two edges may lead from the merged
  node to the same neighbour. Their weights must be added; keeping only one undercounts the cut.
- **Negative weights.** The lemma needs every weight to be zero or more. With negative weights
  the problem becomes much harder.
- **A disconnected graph.** It has a cut of weight 0, and the method finds it: some phase adds a
  node with joining weight 0 last.

## In practice

Global minimum cuts measure how robust a network is: the fewest links whose failure splits it,
weighted by capacity. They appear in clustering and image segmentation (split where the
connections are weakest), in VLSI circuit partitioning and in the analysis of contact networks.
Stoer-Wagner is the deterministic method of choice for small and medium dense graphs, and
libraries such as NetworkX and Boost provide it. For very large sparse graphs, Karger's
randomised contraction algorithm and its refinement by Karger and Stein are simpler to
parallelise, and recent near-linear-time algorithms exist for both weighted and unweighted
graphs.
