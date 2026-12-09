## The idea

Give every node a colour so that no edge joins two nodes of the same colour, and use as
few colours as possible. The nodes might be exams and the edges pairs of exams that share
a student: the colours are then time slots. Or the nodes are variables in a program and
an edge joins two that are needed at the same moment: the colours are processor
registers.

Finding the smallest number of colours is hard in general. The greedy method settles for
a good answer quickly. Number the colours 1, 2, 3 and so on. Take the nodes one at a
time, look at the colours its neighbours already have, and give it the smallest number
that none of them has.

On screen the number beside a node is its colour. The node being coloured is highlighted
while its edges are examined one by one, and it turns green when its colour is fixed. The
list under the graph records the order in which nodes were coloured, and the variables
count the colours used so far.

The rule says nothing about the order of the nodes, and the order turns out to decide
the result. Each animation colours the same graph twice: first in an order supplied with
the input, then with the most connected nodes first, a common rule of thumb. The reasoning
behind it is that a node with many neighbours is the hardest to place, so it should
choose while most colours are still free.

**Two hubs: colouring the leaves first wastes a colour** shows the rule of thumb working.
Taking the six leaves first gives them all colour 1. X then needs 2, and Y, next to both
a leaf and X, needs 3. Starting with X and Y gives them 1 and 2, and every leaf takes
whichever of the two its hub did not.

## Why it works

The colouring is always valid: a node never receives a colour one of its coloured
neighbours has, and neighbours coloured later avoid it in turn.

The number of colours is bounded. A node with d neighbours sees at most d different
colours, so one of the colours 1 to d + 1 is free. Greedy colouring therefore never uses
more than the largest degree plus one.

How far from the best can it be? **Crown graph: four colours or two** is the standard
warning. Every node in the top row is joined to every node in the bottom row except the
one directly below it. The graph is bipartite: colour the top row 1 and the bottom row 2.
The given order alternates A, a, B, b and so on. A and a are not joined, so both get 1.
B and b each see a 1 and get 2. Each new pair sees all the colours used so far. With n
pairs this order uses n colours where 2 would do, so the greedy result can be worse than
the optimum by any factor. In this graph every node has the same degree, so "largest
degree first" decides nothing here. Ties are broken by the nodes' numbering, which lists
the top row first, and that happens to be an ideal order.

For every graph some order makes the greedy method optimal: take a best colouring and
list all the nodes of its first colour, then all of its second, and so on. The difficulty
is only that finding such an order is as hard as finding the colouring.

**Largest degree first is not always best** shows that no simple rule finds it. The given
order uses 3 colours and the degree order 4. B and C have the most edges and are not
joined, so the degree order gives both colour 1. But A, D and F form a triangle, which
needs three colours of its own; F is next to both B and C, A is next to C and D is next to
B. With B and C the same colour, that colour is denied to the whole triangle, and a fourth
is forced. Any order that starts with the three busiest nodes falls into this, whichever
way ties are broken. A colouring with 3 has to give B and C different colours, which
looks wasteful at the moment it is done.

## Cost

One pass looks at every edge from both ends and does constant work per node besides:
O(V + E). To find the smallest free colour, the code marks the colours of the neighbours
in a list indexed by colour and scans it from 1. The scan stops within degree + 1 steps.
The list is not cleared between nodes. Each mark records which node it was made for, so
marks left by earlier nodes are ignored.

Sorting by degree adds O(V log V), or O(V) with a counting sort since degrees are below V.

By contrast, finding the true minimum, the **chromatic number**, is NP-hard. Even
deciding whether three colours are enough is NP-complete. Two colours are easy: that is
the test for a bipartite graph, done by one breadth-first search.

## Pitfalls

- **Treating the greedy answer as the minimum.** It is an upper bound. The crown graph
  shows how loose it can be.
- **Trusting an ordering rule.** Largest degree first usually helps and guarantees
  nothing, as the third input shows.
- **Clearing the list of taken colours for every node.** That costs O(V) per node and
  makes the whole pass O(V²) on a sparse graph.
- **Reading the colours of uncoloured neighbours.** They have none yet. Here they hold 0,
  which is never offered as a colour.
- **Self-loops.** A node joined to itself cannot be coloured at all.
- **Assuming the result is stable.** Renumbering the nodes changes the order of ties and
  can change the number of colours.

## In practice

Compilers assign variables to registers by colouring an interference graph, in which two
variables are joined if they are live at the same time. When the colours run out, a
variable is kept in memory instead. Timetabling, assigning radio frequencies to
transmitters that would interfere, and splitting work into batches that can run in
parallel without touching the same data are all the same problem.

Better orders are cheap to compute. **DSatur** picks, at every step, the node whose
neighbours already show the most different colours; it colours every bipartite graph with
2, the crown included. **Smallest last** repeatedly removes a node of least degree and
colours in the reverse order of removal, which bounds the colours by a property of the
graph that is often far below the largest degree. Planar graphs, such as maps, get at
most 6 colours this way, and the four colour theorem says 4 always exist.

When the minimum really matters, the tools are exact search with backtracking, or a
reduction to a SAT or integer programming solver. Both are practical only on graphs of
modest size.
