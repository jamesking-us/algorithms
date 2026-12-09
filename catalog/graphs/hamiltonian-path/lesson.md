## The idea

A **Hamiltonian path** visits every node of a graph exactly once. If it can also return from
its last node to its first along an edge, it closes into a **Hamiltonian cycle**. The
question sounds like its cousin, the Eulerian path, which uses every *edge* once, but the two
are worlds apart. Whether an Eulerian path exists can be read off the degrees of the nodes in
linear time. Whether a Hamiltonian path exists is NP-complete: no one knows a method that is
fast on every graph, and most researchers believe none exists.

So the method here is a search, and the cleanest search is **backtracking**. Start a path at
some node. Repeatedly extend it to a neighbour of its last node that is not yet on it. If the
path reaches every node, it is done. If the last node has no unused neighbour left to try, the
path is a dead end: take the last node off and try the next neighbour of the node before it.
If every possibility from a start fails, try the next start. A cycle passes through every node
anyway, so when a cycle is asked for, the search starts only from the first node, and it also
checks for an edge from the last node back to the first.

On screen the path is orange and its first node pink; the **path** stack beside the graph lists
the nodes in the order they were added, the last on top. Each pulse is the search looking at a
neighbour of the path's end. When a node is added, it and its edge turn orange and the node is
pushed on the stack. When the search backs out of a dead end, the node is popped and its colour
cleared. A path found at the end turns green.

In **A path found after some backtracking** the search starts at A and first tries A → B → C,
which leads into dead ends, before it settles on A, B, G, C, D, E, F. In **A Hamiltonian
cycle** it finds A, F, E, D, C, B, G and the closing edge G – A. In **A path exists, but no
cycle**, the graph links A and B on one side with X, Y and Z on the other. The path X, A, Y, B,
Z exists, but the search for a cycle runs out of options: a cycle must alternate between the two
sides, so it needs as many nodes on each. In **Three long arms: no path at all** the centre A
has three arms of two nodes each. A path can run along two of the arms through A, but never
reach the third, and the search confirms this from every start.

## Why it works

The search is exhaustive. At each step it tries every unused neighbour of the path's end, in
order, and only gives up on a partial path when all of them have failed. Every Hamiltonian path
from a given start is a sequence of such choices, so if one exists, the search reaches it; if
the search fails from every start, none exists. Undoing a step restores exactly the state
before it, the stack and the marks included, so the paths tried later are not disturbed by
earlier failures.

What backtracking gains over listing every ordering of the nodes is **pruning**: a partial path
is abandoned the moment its end has nowhere new to go, so whole families of orderings that share
that beginning are never generated. How much this saves depends entirely on the graph.

## Cost

In the worst case the search explores every simple path, and a dense graph on n nodes has on
the order of n! of them: O(n!) time with O(n) space for the path and the marks. A sparse graph
prunes much more. The best case is a path found at the first try, O(n) extensions.

Better exact methods exist but remain exponential. The Bellman-Held-Karp dynamic program over
subsets of nodes decides the question in O(2ⁿ · n²) time and O(2ⁿ · n) space, practical up to
about 25 nodes; randomised algebraic methods reach about O(1.66ⁿ) for undirected graphs.

## Pitfalls

- **Forgetting to undo.** Every change made when a node is added (the on-path flag, the stack,
  the marks) must be reversed when it is removed. Missing one makes later branches skip nodes
  that are actually free.
- **Trying only one start for a path.** A path may have to start at a particular node, such as
  an end of a long arm. Only a cycle can start anywhere.
- **Confusing the problem with the Eulerian path.** Using every edge once is easy; using every
  node once is hard.
- **Expecting speed from small graphs.** Twenty nodes can already be far too many for plain
  backtracking. Add pruning, such as rejecting a partial path that leaves an unvisited node with
  no unvisited neighbour, or use the subset dynamic program.

## In practice

Hamiltonian cycles are the skeleton of the travelling salesman problem, which asks for the
cheapest one in a weighted complete graph and is solved in practice by branch and bound and by
heuristics rather than exhaustive search. Hamiltonian paths appear in genome assembly (in its
older overlap-graph form, since replaced by Eulerian methods on de Bruijn graphs precisely
because those are easy), in puzzle solving such as the knight's tour, and in the design of Gray
codes, which are Hamiltonian paths on a hypercube. Backtracking of this shape is the general
pattern behind N-queens, Sudoku and many constraint problems.
