## The idea

In a directed graph with a chosen **root**, an **arborescence** is a set of edges that gives
every other node exactly one way in, so that following the edges from the root reaches every
node. It is the directed version of a spanning tree, and the problem is to find the cheapest
one. Prim's and Kruskal's algorithms do not work here: the cheapest edge out of a growing tree
may point the wrong way, and the cheapest edge overall may enter a node that already has a
better way in.

The algorithm found by Chu and Liu (1965) and independently by Edmonds (1967) starts from the
obvious guess. Every node except the root needs exactly one incoming edge, so give each its
cheapest. If those edges contain no cycle, they form an arborescence, and nothing can be
cheaper: each node already pays the least it possibly can. If they do contain a cycle, the
algorithm **contracts** the cycle into a single node, adjusts the weights of the edges that
enter it, solves the smaller problem the same way, and then **expands** the cycle again.

The adjustment is the clever part. An edge that enters the cycle at node v will, if chosen,
replace v's own cheapest edge, so what it really costs is its weight *minus* the weight of v's
choice. After the contraction every edge into the cycle carries that difference.

On screen the root is pink. Each round pulses along every edge into a node other than the
root and marks each node's cheapest one yellow. A cycle among them turns orange, the note
names its nodes, and the cycle is contracted. Nodes cannot be merged in the picture, so the
contraction shows in the weights and marks: the edges entering the cycle get their new, lower
weights, any other edge between two nodes of the cycle is ruled out in grey, and the number
beside each node of the cycle is how much has now been taken off every edge into it. The
**call stack** shows one `solve` per level of contraction. On the way back up, each cycle is
expanded: the note says which chosen edge enters it, and that edge's head drops its own choice,
which turns grey. At the end the original weights return and the arborescence is light blue.

In **One cycle to contract** B, C and D choose each other. A → B costs 6, B's own choice costs
1, so A → B now costs 5, and it wins against A → D, also 5, by coming first. Expanding drops
D → B, and the answer is R → A, A → B, B → C and C → D, weighing 14. In **A cycle through a
contracted node** the cycle B, C contracts, and then that merged node and D choose each other
and form a second cycle; R → B is repriced twice, from 30 to 29 to 27, and R → D, repriced from
20 to 18, wins in the end. **Two cycles, then a cycle of the two** contracts one triangle, then
the other, then the pair of merged nodes. In **Nodes the root cannot reach** C, D and E have
edges only among themselves; once they are merged, no edge leads into them at all, and the
algorithm reports that no arborescence exists.

## Why it works

Subtracting the same amount from every edge into a node v does not change which arborescence
is cheapest, because every arborescence uses exactly one edge into v. So the algorithm may as
well take each node's cheapest incoming weight off all its incoming edges. Then every node has
an incoming edge of weight 0, and the chosen edges cost nothing.

If those zero-weight edges form an arborescence, it costs 0 in the adjusted weights, nothing
can cost less, and it is the answer. Otherwise they contain a cycle C. The key fact is that
**some cheapest arborescence uses all of C's edges but one**. Take any cheapest arborescence:
it enters C from outside at least once, and inside C one can swap edges so that it enters C
exactly once and uses the cycle's zero-weight edges everywhere else, without raising the
cost. So it is enough to decide where to enter C, which is exactly the problem on the
contracted graph with the adjusted weights. Its answer, expanded by adding C's edges except
the one into the entry node, is a cheapest arborescence of the original graph.

If some node, or merged group, has no incoming edge at all, nothing outside it can reach it,
and no arborescence exists. This shows up either at once or only after contraction, as in
**Nodes the root cannot reach**.

## Cost

Each level looks at every edge once to choose the cheapest incoming edges and once more to
build the contracted graph, O(E), and finds a cycle in O(V). Each contraction removes at least
one node, so there are at most V − 1 levels: O(V · E) in all, with O(V + E) space for one
level's edges at a time. Tarjan's implementation with mergeable heaps reaches O(E log V), and
Gabow, Galil, Spencer and Tarjan's O(E + V log V).

## Pitfalls

- **Using an undirected method.** Prim's and Kruskal's algorithms answer a different
  question. Greedily growing a tree from the root by the cheapest outgoing edge can be
  arbitrarily bad on directed graphs.
- **Forgetting to adjust the weights.** Contracting without subtracting each node's chosen
  weight from its incoming edges compares entries into the cycle wrongly, because entering at
  different nodes saves different amounts.
- **Expanding incorrectly.** When the cycle is expanded, exactly one of its edges is dropped:
  the one into the node where the chosen outside edge enters. Dropping any other edge leaves a
  node with two ways in and another with none.
- **Self-loops and edges into the root.** Neither can be in an arborescence. Self-loops appear
  naturally after contraction (edges between two nodes of the cycle) and must be discarded.
- **Assuming reachability.** Check that every node can be reached from the root, or detect the
  failure as here, when a node or merged group has no incoming edge.

## In practice

Minimum arborescences appear wherever a directed structure must be chosen as cheaply as
possible: broadcast and multicast trees in networks, phylogenetic and evolutionary trees, and
above all **dependency parsing** in natural language processing, where each word chooses its
head word and the parse must form a tree rooted at the sentence's main verb. There, the
Chu-Liu/Edmonds algorithm finds the highest-scoring tree among all possible ones. NetworkX
provides it as `minimum_spanning_arborescence`. The contraction idea, with careful
bookkeeping, also underlies Edmonds' blossom algorithm for matching in general graphs.
