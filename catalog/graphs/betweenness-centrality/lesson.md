## The idea

Which node of a network matters most? One answer is the node that most traffic has to pass
through. The **betweenness** of a node `v` counts, over all pairs of other nodes `s` and
`t`, the share of the shortest paths from `s` to `t` that go through `v`. If there are two
shortest paths from `s` to `t` and one of them passes through `v`, that pair adds one half.

Counting this pair by pair means listing shortest paths for every pair, which is slow.
**Brandes' algorithm** gets the same totals with one breadth-first search per source node
and one pass back over the nodes it found.

On screen the number in each node is its betweenness so far. The source of the current
search is pink. The table **counts** has one column per node:

- `distance`, the number of edges from the source;
- `paths`, the number of shortest paths from the source;
- `dependency`, how much the source depends on the node, explained below.

The breadth-first search uses the queue `queue`, discovered nodes turn yellow and processed
nodes blue, and the edges that lie on shortest paths from the source turn light blue. Each
processed node is also pushed on the stack `order`. Then the stack is emptied, farthest
nodes first, and each node turns green as its dependency is final. Only the first few
sources are shown step by step; the rest run unseen, and only their totals appear.

## Why it works

**Counting paths.** In a breadth-first search, a shortest path to `w` ends with an edge
from a node `v` one step closer to the source. So the number of shortest paths to `w` is
the sum of the numbers for all such `v`. The search adds each `v`'s count to `w`'s as it
finds the edge, and every `v` is complete by then, because it was taken off the queue
earlier.

**Counting dependency.** The dependency of the source `s` on a node `v` is the sum, over
all targets `t`, of the share of shortest paths from `s` to `t` that pass through `v`.
Brandes showed that it satisfies

`dependency(v) = Σ paths(v) / paths(w) · (1 + dependency(w))`

summed over the nodes `w` one step farther from `s` that `v` leads to. A fraction
`paths(v) / paths(w)` of the shortest paths to `w` come through `v`. The `1` counts `w`
itself as a target, and `dependency(w)` counts all the targets beyond it. Every term on the
right belongs to a node farther away, so the formula is evaluated farthest first: the
stack hands the nodes back in reverse order of distance.

The betweenness of `v` is the sum of its dependencies over all sources. Each pair is then
counted once from each end, so in an undirected graph the totals are halved at the end,
as the last note says.

In **Two triangles joined by a bridge**, everything from one triangle to the other crosses
C, D and E. D lies between the three nodes on either side, 3 · 3 = 9 pairs; C lies between
A and B on one side and the four nodes on the other, 8 pairs. The nodes in the corners lie
on no shortest path at all. In **Two shortest routes share the credit**, A reaches D by way
of B or of C, and the `paths` row shows the 2 at D. B and C each get half of every pair
whose paths split there, and end at 1 each. In **A ring: every node alike**, every node
ends at 2; the pairs on opposite sides of the ring have two shortest paths and split them.

## Cost

Each breadth-first search and the pass back over its stack take `O(V + E)` time, so the
whole algorithm takes `O(V · E)` on an unweighted graph, against `O(V³)` for counting
pair by pair with all-pairs shortest paths. Memory is `O(V + E)`: each search keeps its
counts and, for each node, the list of nodes just before it.

For weighted graphs the breadth-first search becomes Dijkstra's algorithm and the
stack receives the nodes in the order they are settled. The total is then
`O(V · E + V² log V)`.

## Pitfalls

- **Counting paths with integers that overflow.** The number of shortest paths can grow
  exponentially with the size of the graph. Large graphs need floating-point or arbitrary
  precision counts.
- **Forgetting to halve.** In an undirected graph each pair is reached from both ends.
  Directed graphs are not halved.
- **Adding to the wrong nodes.** Only the nodes one step closer to the source lead to `w`.
  A neighbour at the same distance is not on a shortest path to it, even though an edge
  joins them.
- **Evaluating dependencies in the wrong order.** The formula needs the farther nodes
  first. Processing nodes in the order the search found them gives wrong totals.
- **Comparing graphs of different sizes.** The totals grow with the number of pairs.
  Divide by `(n − 1)(n − 2) / 2` to compare.

## In practice

Betweenness is one of the standard centrality measures in network analysis. It finds
bridges between groups in social networks, critical routers and links in communication
networks, and bottleneck proteins in interaction networks. The Girvan–Newman method for
finding communities repeatedly removes the edge with the highest betweenness, which for
edges is computed the same way.

Brandes' algorithm, from 2001, is what libraries such as NetworkX and igraph implement. On
graphs with millions of nodes even `O(V · E)` is too much, and the usual fix is to run the
search from a random sample of sources and scale the result up, which gives good estimates
of the most central nodes.

Compare this topic with breadth-first search, which is the first half of every round
here, and with PageRank, which measures importance by incoming links instead of by the
paths that pass through.
