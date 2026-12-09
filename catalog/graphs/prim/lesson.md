## The idea

A **spanning tree** is a set of edges that connects every node without forming a cycle. A
**minimum** spanning tree is one whose weights add up to as little as possible.

Prim's algorithm grows the tree from a start node. At every step it looks at all the edges
with one end inside the tree and one end outside, and adds the cheapest.

The number beside a node outside the tree is the weight of the cheapest edge found so far
that would attach it. Yellow nodes wait in the priority queue with that number as their
priority. The node at the front joins the tree: it turns green, the edge that gave it its
number turns blue, and `total weight` grows. Then its own edges are examined, and any outside
neighbour that it can attach more cheaply gets a lower number.

## Why it works

The blue edges are always part of some minimum spanning tree. Suppose that is true, and let
e be the cheapest edge leaving the green region. Take a minimum spanning tree that contains
the blue edges. If e is not in it, adding e creates a cycle, and that cycle must cross the
border of the green region a second time, along some edge f that is not blue and weighs at
least as much as e. Swap f for e: still a spanning tree, no heavier, and it contains the blue
edges and e. So the claim survives every step, and when all nodes are green the blue edges
are a minimum spanning tree.

## Cost

The loop is Dijkstra's, so the cost is too: with a binary heap, `O((V + E) log V)`. This
implementation pushes a new entry whenever a number drops and skips stale entries when they
surface; at the end of the network input five leftovers are discarded.

## Pitfalls

- **Adding up distances.** The priority is the weight of one edge, not the cost of the route
  from the start. Use the route cost and you have Dijkstra's algorithm and a different tree.
  The **Weighted network of 10 nodes** is the same graph as in Dijkstra's lesson: there the
  tree keeps B–E (weight 10), here E is attached through G for 3.
- **Lowering a node that is already in the tree.** The test `not in_tree[v]` is essential.
  An edge to a green node can easily weigh less than the edge that attached it.
- **Disconnected graphs.** In the **Disconnected graph** input F, G and H are never reached.
  The result spans only the start node's component. Count the edges: a spanning tree of the
  whole graph has V − 1.
- **Ties.** With equal weights several trees are minimum. In the **Equal weights** input Prim
  takes the whole top row; Kruskal's algorithm chooses differently; both total 10.

## In practice

Laying cable, pipes or roads to connect every site at least cost is the textbook use. Minimum
spanning trees also drive clustering (remove the heaviest tree edges), give a quick
approximation for the travelling salesman problem, and generate mazes when the weights are
random. Prim's algorithm suits dense graphs; with a plain array in place of the heap it runs
in `O(V²)`. For sparse graphs or edges that are already sorted, Kruskal's is usually simpler.
