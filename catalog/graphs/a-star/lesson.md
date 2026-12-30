## The idea

Dijkstra's algorithm expands cells in order of their cost from the start, so it spreads out
evenly in every direction. A* adds one number to each priority: an **estimate** of the cost
still to go. On a grid where you move up, down, left and right, the estimate is the
Manhattan distance to the goal.

Cells that lead towards the goal now look cheaper than cells that lead away, so the search
leans in the right direction. The number in each cell is its cost from the start. Yellow
cells are in the open set, blue ones have been expanded, and the path is drawn at the end.

## Why it works

Call the cost so far `g`, the estimate `h`, and their sum `f`. A* always expands the open
cell with the smallest `f`.

If `h` never **overestimates** the true remaining cost, then when the goal is taken from the
open set its `g` is optimal: any cheaper route would pass through an open cell whose `f` is
no larger than that cheaper route's total, and that cell would have been taken first.

Manhattan distance never overestimates here, because every step moves one cell and walls can
only make the real route longer.

## Cost

It depends entirely on the estimate. With `h = 0` everywhere, A* is exactly Dijkstra's
algorithm. With a perfect estimate it walks straight to the goal. Between those, a better
estimate means fewer cells expanded. Compare **Open field** with **Maze**: where walls make
the estimate misleading, A* has to explore more.

## Pitfalls

- **An estimate that overestimates** makes A* faster but lets it return a longer path.
- **An estimate that is never too high, but uneven.** This version settles a cell the first
  time it is taken and never looks at it again. That is safe only if the estimate also never
  falls by more than the cost of the step between two neighbours. Manhattan distance on a
  grid never does. With an estimate that can, a settled cell must be opened again when a
  cheaper way to it turns up.
- **Ties.** Many cells can share the same `f`. How ties are broken changes which cells are
  explored, though not the length of the answer. Here ties go to the lower-numbered cell.
- **Wrong estimate for the movement rules.** If diagonal moves are allowed, Manhattan
  distance overestimates; use the diagonal or straight-line distance instead.
- **No route.** A* then expands everything reachable before giving up, as **No route** shows.

## In practice

A* is the standard pathfinder in games and robotics. Real systems speed it up with
precomputed tables, hierarchies of maps, or by searching from both ends at once.
