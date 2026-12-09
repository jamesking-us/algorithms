## The idea

An undirected graph can be in several pieces. A **connected component** is one piece: a set
of nodes that can all reach each other, together with everything they can reach.

Scan the nodes in order. A node without a number starts a new component: give it the next
number and flood outwards from it with breadth-first search, stamping the same number on
every node the flood reaches. When the queue is empty that component is complete, and the
scan moves on, skipping nodes that already have a number.

The number beside each node is its component. `components` counts how many have been found.

## Why it works

A flood stops only when every node it reached has had all its edges examined, so no edge
leads from a numbered node of this component to a node without a number. The flood therefore
reaches everything connected to its starting node, and it cannot reach anything else.

So when the scan arrives at a node, either that node belongs to a component that is already
complete and numbered, or it has no number and nothing found so far is connected to it. Each
number ends up marking exactly one whole component.

## Cost

Across all the floods together, every node enters the queue once and every edge is examined
once from each end. The scan itself looks at each node once more. `O(V + E)` time however many
components there are, and `O(V)` space for the numbers and the queue.

## Pitfalls

- **Clearing the marks between floods.** The numbers must survive from one flood to the next.
  Resetting them makes later floods repeat earlier work and count components twice.
- **Isolated nodes.** In the **Isolated nodes** input B and H have no edges at all, and each
  is a component of its own. Code that only walks the edge list never sees them.
- **Directed graphs.** With one-way edges "A reaches B" no longer means "B reaches A". The
  matching question there is answered by strongly connected components.
- **The numbers themselves mean nothing.** They follow the order of the scan. Only which
  nodes share a number matters.

## In practice

This is the flood fill of a paint program, the island counter of grid puzzles, and the check
that a network is still in one piece. Depth-first search does the job equally well. If edges
arrive one at a time and the question is asked again and again, a union-find structure keeps
the components up to date without starting over; Kruskal's algorithm uses one.
