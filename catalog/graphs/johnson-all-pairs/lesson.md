## The idea

The task is the distance from every node to every other node. If no edge is negative, the
obvious plan is to run Dijkstra's algorithm once from each node. On a sparse graph that is
much cheaper than Floyd-Warshall. But Dijkstra's algorithm gives wrong answers when an edge
has a negative weight, and Bellman-Ford from every node, which does not mind negative
weights, is slow.

Johnson's algorithm changes the weights so that none is negative, in a way that leaves
every shortest path the shortest. Then it runs Dijkstra's algorithm from each node after
all. It has three steps, and the screen shows them in order.

1. **Give every node a number h.** A new node q is added with an edge of weight 0 to every
   other node, and Bellman-Ford runs once from q. The number beside each node of the first
   graph is its distance from q, which is called its **potential** h. `pass` counts the
   Bellman-Ford passes. The potentials are zero or negative: q reaches every node at cost
   0, and a negative edge can only pull a number lower. When the passes are over, q has
   done its work and turns grey.
2. **Reweight every edge.** The edge u → v gets the new weight
   w′ = w + h(u) − h(v). The `weights` table has a column for each edge, with the old
   weight in row `w` and the new one in row `w′`. The second graph, `reweighted`, is the
   same graph drawn with the new weights. None of them is negative.
3. **Run Dijkstra's algorithm from each node** on the second graph, and turn each result
   back into a real distance: the distance from u to v is the reweighted distance
   − h(u) + h(v). `source` is the node the current run starts from, and each run fills one
   row of the `dist` table. The first run is shown step by step, with the numbers beside
   the nodes as its tentative distances. For the later runs only the results appear.

In **A detour through a negative edge beats the direct edge** the edge B → C costs −3.
Bellman-Ford gives h = 0, 0, −3 and −1 for A, B, C and D. The edge A → C has weight 2 and
becomes 2 + 0 − (−3) = 5, while B → C becomes −3 + 0 + 3 = 0. Dijkstra's algorithm from A
then finds C at 4, through B, and not at 5 along the direct edge. The real distance is
4 − h(A) + h(C) = 4 − 0 − 3 = 1, which is the detour's 4 − 3.

## Why it works

**The new weights are never negative.** h(v) is a shortest distance from q, and one way
to reach v is to reach u first and then take the edge, so h(v) ≤ h(u) + w. Move h(v) to
the other side: w + h(u) − h(v) ≥ 0. That is exactly w′. An edge that lies on a shortest
path from q gets the new weight 0, which is why the `w′` row has so many zeros.

**The shortest paths stay the same.** Add up the new weights along any path from u to v.
Each node in the middle of the path appears twice, once added as the start of an edge and
once subtracted as the end of the edge before it, so it cancels. What is left is the old
length of the path plus h(u) − h(v). Every path from u to v is shifted by that same
amount, so the path that was shortest is still shortest. This is why adding a constant to
every edge does not work instead: that would add more to paths with more edges, and could
change which path wins.

**Why q is needed.** Bellman-Ford has to start somewhere that reaches every node, or some
nodes would get no potential. No node of the graph is guaranteed to do that. The new node
is, and since no edge leads into it, it creates no new path between the old nodes.

**A negative cycle** means there are no shortest paths at all: going round once more always
costs less. A cheapest route never needs as many edges as there are nodes, so Bellman-Ford
knows something is wrong when the pass with that number still lowers a value. In
**A negative cycle** the cycle A → B → C → A adds up to −1. It is marked, the note says
so, and the algorithm stops without reweighting anything.

## Cost

Bellman-Ford runs once: O(V · E). Dijkstra's algorithm with a binary heap runs V times:
O(V · E log V). The total is **O(V · E log V)**, and the Bellman-Ford run does not show in
it. Space is O(V²) for the table of answers, which any all-pairs method needs, and
O(V + E) for the rest.

Floyd-Warshall costs O(V³) whatever the graph looks like. With E close to V², Johnson's
algorithm is O(V³ log V), which is worse, and Floyd-Warshall's three plain loops are also
much faster per step. With E close to V, as in road maps and most dependency graphs,
Johnson's algorithm is about O(V² log V). For a thousand nodes and a few thousand edges
that is tens of millions of steps against a billion.

## Pitfalls

- **Getting the sign wrong.** The new weight is w + h(u) − h(v), and the way back is
  d′ − h(u) + h(v). Swapping u and v in either makes weights negative or answers wrong.
  **Five nodes, two negative edges** is a good check: its distance from D to C must come
  out as −5.
- **Forgetting to convert back.** The numbers Dijkstra's algorithm produces are distances
  in the reweighted graph. They rank routes from one source correctly, but they are not
  the answer.
- **Leaving q in.** It is only there for Bellman-Ford. The Dijkstra runs and the table
  must not include it.
- **Starting Bellman-Ford from a node of the graph.** Nodes it cannot reach get no
  potential, and the formula has nothing to use for them.
- **Unreachable pairs.** If v cannot be reached from u, the cell stays empty. Do not apply
  the conversion to a stand-in for infinity: a large number plus h(v) − h(u) is a wrong
  finite distance.
- **Skipping the negative-cycle check.** The potentials are then meaningless, some new
  weights come out negative, and Dijkstra's algorithm fails without saying so.

## In practice

If no edge is negative, skip the first two steps. **No negative edges: nothing changes**
shows what happens otherwise: every h is 0, both rows of the `weights` table are equal, and
the work was spent on nothing.

The reweighting is used far more often than the whole algorithm. Minimum-cost flow by
successive shortest paths keeps a potential for every node so that each search can use
Dijkstra's algorithm, although the residual graph has negative edges. A* is the same
trick seen from the other side: its estimate is a potential, and A* with a consistent
estimate is Dijkstra's algorithm on reweighted edges. Suurballe's algorithm for two
disjoint paths reweights in the same way.

Libraries offer it directly: `scipy.sparse.csgraph.johnson`, NetworkX's `johnson`, and
Boost's `johnson_all_pairs_shortest_paths`. For dense graphs, or graphs with a few hundred
nodes at most, Floyd-Warshall is simpler and usually faster.
