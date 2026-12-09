## The idea

A* on a grid finds the cheapest path made of steps between neighbouring cells. With eight
directions those paths can only head along a row, a column or a diagonal, so a route to a
point that is four rows up and nine columns across has to go diagonally for a while and
then straight, with a kink. A unit walking it zigzags. The straight line would be shorter.

**Theta*** is A* with one extra question. When a cell `u` is expanded and offers a route to
its neighbour `v`, Theta* first asks whether `v` can **see** `u`'s parent: whether the
straight line between their centres touches no wall. If it can, `v` takes `u`'s parent as
its own parent, and its cost is the parent's cost plus the length of that straight line.
If it cannot, `v` is reached from `u` as in A*. Parents are therefore not neighbours but
turning points, and the path is a chain of straight lines at any angle.

The map shows the search. The number in a cell is its cost from the start, a real number
now, since lengths along a line at any angle need square roots. A cell in the queue `open`
is yellow, the cell being expanded orange, and expanded cells blue; the goal is purple.
`expanded` counts the cells taken off the queue. The first time a cell takes its
grandparent as parent, a note points it out. At the end the path is drawn in red, with its
turning points in pink. The second grid, **a-star**, shows the path that plain A* finds
with the same eight steps, and the two lengths are compared.

## Why it works

Each time a cell is reached through its grandparent instead of its parent, the corner at
the parent is cut, and by the triangle inequality the straight line is never longer than
the two legs it replaces. Applied as the search proceeds, this straightens the path one
corner at a time. The rest is A*: the queue is ordered by cost plus the straight-line
distance to the goal, which never overestimates, and a cell's cost only ever goes down.

In **Open field: one straight line** the start can see every cell, so every cell's parent
is the start and its cost is its exact distance. The goal is taken off the queue at
`√(4² + 9²) ≈ 9.85`, while the A* path, four diagonal steps and five straight ones, is
`5 + 4√2 ≈ 10.66` long.

Line of sight is tested by walking the grid cells the segment passes through, using only
whole numbers. A segment that passes exactly through the corner where four cells meet
touches all four, and is blocked if any of them is a wall. That matches the rule for single
steps: a diagonal step may not cut a corner.

Theta* is **not** guaranteed to find the shortest any-angle path. Turning points are always
cell centres, and the true shortest path turns at the corners of walls. In **Round the end
of a wall** the path turns at the centre of the cell diagonally above the top of the
wall, and is 11.40 long. A string pulled tight round the corner of the wall would be about
10.89. It is still shorter than the A* path, 11.66, and it looks like a path a person
would walk.

## Cost

Theta* expands about as many cells as A*, often fewer. Its costs are straight-line
distances, like its estimate, so fewer cells look as promising as the ones on the way to
the goal:

| Input | Theta*: expanded | A*: expanded | Theta* length | A* length |
| --- | --- | --- | --- | --- |
| **Open field: one straight line** | 12 | 27 | 9.85 | 10.66 |
| **Round the end of a wall** | 25 | 28 | 11.40 | 11.66 |
| **Scattered blocks** | 27 | 31 | 11.78 | 12.66 |

Each offer to a neighbour costs a line-of-sight test, which walks up to `O(√V)` cells on a
square map. With `V` cells and the queue, the total is `O(V log V + V√V)` in the worst case.
Space is `O(V)`, as for A*.

## Pitfalls

- **Expecting the shortest path.** As **Round the end of a wall** shows, Theta* turns at
  cell centres. Variants such as Anya find the true shortest any-angle path, at a cost in
  complexity.
- **Leaky line of sight.** A test that only samples points along the segment, or that
  ignores segments passing exactly through a corner, lets paths slip between two walls that
  touch diagonally.
- **Mixing the rules.** Line of sight and single steps must agree on corners. If a step may
  not cut a corner but a line may, a path can appear that a unit cannot follow.
- **Rounding.** Costs are sums of square roots and are rarely whole numbers. Compare them
  directly, as A* does, but do not expect two routes of equal length to compare as equal.
- **Comparing with the wrong A*.** A* with four directions and the Manhattan distance is a
  different problem. The fair comparison is A* with the same eight steps and the same
  estimate, as on the second grid.

## In practice

Any-angle planning is used for units in strategy games and for mobile robots on occupancy
grids, where paths with fewer turns are shorter and easier to follow. The common
alternative is to run A* and then smooth the path afterwards by removing every turning
point the line of sight allows. That is cheaper, but it can only straighten the path A*
chose; Theta* considers the straight lines while choosing.

Lazy Theta* postpones the line-of-sight test until a cell is expanded, which saves most of
the tests on open maps. Field D* brings the same idea to replanning when the map changes.

Compare this topic with A* and with jump point search: all three use the same grid of eight
directions, and only Theta* leaves it.
