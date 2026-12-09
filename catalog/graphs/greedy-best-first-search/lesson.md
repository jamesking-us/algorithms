## The idea

A* chooses the next cell by adding two numbers: the cost of getting there and an estimate
of the cost still to go. Greedy best-first search throws the first number away. It always
expands the open cell that **looks** closest to the goal, however long the way there was.

The number in each cell is that estimate: the Manhattan distance to the goal, counted as if
there were no walls. The search always takes the yellow cell with the smallest number.
Yellow cells are in the open set, blue ones have been expanded, and the path is drawn at
the end. `steps` is its length.

## Why it works

It works in one sense and not in another.

It always finds a route if there is one. Every cell goes into the open set once, when it is
first discovered, and stays there until it is expanded. So any route from the start to an
undiscovered cell passes through an open cell, and the open set can only run empty when
everything reachable has been expanded.

It does not promise a shortest route. Each cell remembers the neighbour that discovered it
first, and that neighbour was chosen for looking close to the goal, not for being close to
the start. Nothing ever revises the choice. A* does revise it, and that is the difference.

## Cost

Where the estimate is honest, greedy search is hard to beat. In **A wall with one gap** it
expands 27 cells and A* expands 56, for the same 17-step path.

**A tempting wrong turn** shows the price. The goal lies down and to the right, behind a
wall. Heading straight for it leads down the left side of the wall and all the way round
the far end of its foot: 18 steps. The shortest route goes through the gap at the top and
takes 14, but its first step leads away from the goal, so greedy search never tries it. A*
finds the 14-step route on this map and expands 50 cells to do so, where greedy expands 23.

In **Maze** the difference is larger: 46 steps, where A* finds 30. And when there is no
route at all, as in **No route**, both expand every cell they can reach.

## Pitfalls

- **Do not use it when the length of the path matters.** There is no bound on how much
  longer than the best its answer can be.
- **Pockets and dead ends.** A hollow that opens towards the start is filled completely
  before the search turns round.
- **Remember what has been discovered.** Without that record the search walks back and
  forth between the two best-looking cells for ever.
- **Ties.** Many cells share an estimate, and how ties are broken changes the route. Here
  ties go to the lower-numbered cell.
- **Step costs are ignored.** On a map with roads and swamp it walks straight through the
  swamp.

## In practice

Greedy best-first search is used where any reasonable path is wanted quickly: huge game
maps, puzzle solvers, automated planners. The usual compromise is weighted A*, which adds
the cost so far to the estimate multiplied by a factor greater than 1. A factor of 1 is A*
itself. Larger factors behave more and more like greedy search, and the path can be longer
than the best by at most that factor.
