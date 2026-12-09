## The idea

A graph is **bipartite** if its nodes can be split into two sides so that every edge joins
one side to the other. Workers and the jobs they can do form such a graph. So do the black
and white squares of a chessboard.

To find out, try to build the split. Put one node on side 0. Its neighbours then have to go
on side 1, their neighbours on side 0, and so on. Breadth-first search carries this out: the
number beside each node is its side, and the light blue edges are the ones that forced a
choice.

Each time the search looks along an edge to a node that already has a side, there are two
cases. If it is the other side, all is well. If it is the same side, the split cannot be
completed, and the search stops. The highlighted edges then show the reason: a cycle with
an odd number of edges.

## Why it works

After the first node of a component, no choice is free. Each node's side is forced by the
node that discovered it, and it equals 0 or 1 according to whether its distance from the
first node is even or odd. So within a component there is only one split to try, apart from
swapping the names of the sides.

If the search ends without a clash, every edge has been looked at from both ends and found
to cross between the sides. The split is correct.

If it finds a clash, two joined nodes are at the same distance from the first node. Walk
back from each towards the first node, along the edges that discovered them, until the two
walks meet. The walks are equally long, and the clashing edge closes them into a cycle with
an odd number of edges. No split can handle an odd cycle, because sides would have to
alternate all the way round. So the answer "not bipartite" comes with a proof: in
**A ring of five** the whole ring lights up.

Together these say that a graph is bipartite exactly when it has no odd cycle.

## Cost

This is breadth-first search with one extra comparison per edge: `O(V + E)` time and `O(V)`
space.

## Pitfalls

- **Graphs in several pieces.** One search colours only what it can reach. In
  **Two components** the square passes, and only the restart at X finds the triangle.
- **Look at coloured neighbours too.** Skipping a neighbour because it has already been
  visited skips exactly the edges that can reveal a clash.
- **Do not judge by the drawing.** In **A hexagon with a long diagonal** the diagonal cuts
  the ring into two cycles of four edges, and the graph is still bipartite. A diagonal from
  A to C would make a triangle.
- **A node joined to itself** makes a graph non-bipartite at once.

## In practice

Many matching problems, such as assigning people to tasks or students to places, need a
bipartite graph, and this check is the first step. It also answers whether a set of
conflicts can be resolved with two groups, two time slots or two colours. Every tree is
bipartite, and so is every grid. When edges arrive one at a time, a union-find structure
that also stores each node's side keeps the answer up to date.
