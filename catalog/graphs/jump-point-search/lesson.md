## The idea

On a grid where every step costs the same, a shortest path is rarely alone. To go five
cells right and two up you can take the two diagonal steps first, last, or anywhere in
between, and every order costs the same. A* cannot tell these paths apart, so it puts the
cells of all of them into its queue.

Jump point search is A* with one change: from the cell it expands, it does not look at the
neighbours. It **scans** in a straight line, cell after cell, and puts into the queue only
the cell where the scan has a reason to stop. Such a cell is a **jump point**. The cells
the scan passed over never enter the queue at all.

Here a step goes to any of the eight neighbours. A straight step costs 10 and a diagonal
step 14, which is close to 10 · √2 and keeps every number whole. A diagonal step may not
cut a corner: both cells it passes between must be open. The estimate of the cost still to
go is the **octile distance**: diagonal steps until the goal is in the same row or column,
then straight steps, in the same 10 and 14.

On screen the goal is pink. A cell that a scan passes over turns blue. A jump point turns
yellow when it enters the queue and shows its cost from the start, and turns green once
it has been expanded. `scan` names the direction being scanned and `expanded` counts the
cells taken off the queue. At the end the path is drawn through the jump points, and the cells
with a number in them are the only ones that were ever in the queue.

A scan stops for one of three reasons.

- **It reaches the goal.**
- **A wall ends on one side.** In **A wall to go round** the scan east along row 7 passes
  under the wall and stops at (7, 8). The cell above it, (6, 8), is open, but the cell
  above the one before is wall, so no diagonal step leads into (6, 8) from behind. A best
  path to (6, 8) may have to come through (7, 8) and turn there. (6, 8) is called a
  **forced neighbour**, and a note points this stop out.
- **On a diagonal, a straight scan from the cell finds one of the two above.** A diagonal
  scan sends a straight scan along its row and its column from every cell it steps on. In
  **Open field** the scan north-east from the start reaches (1, 6), and the scan east from
  there runs into the goal. So (1, 6) enters the queue: it is where the path leaves the
  diagonal.

A scan that runs into a wall or the edge of the map without stopping adds nothing.

A jump point is not expanded in all eight directions. It continues in the direction it was
reached from, and turns only towards its forced neighbours; after a diagonal it also scans
the two straight directions that make up the diagonal. Only the start scans all eight.

## Why it works

Among all the equally cheap ways to reach a cell, jump point search keeps one: the way
that takes its diagonal steps as early as it can. When the search arrives at a cell from
some direction, each neighbour falls into one of two groups. Either it can be reached
from the previous cell just as cheaply without passing through this cell, and then it is
somebody else's job, or it cannot, and then this cell must handle it.

Arriving by a straight step with no wall nearby, only the cell straight ahead is in the
second group. The cells beside this one, and the cells diagonally ahead, are reached at
the same cost or less by leaving the straight line one step earlier with a diagonal. So
the search may keep walking. A wall beside the line changes that: the earlier diagonal
would cut its corner, the cell just past the wall can now be reached best through here,
and the walk has to stop and offer the turn to the queue. Arriving by a diagonal step, the
second group is the cell diagonally ahead and the two straight directions.

Nothing is skipped for good: every cell on some best path that the scan passed over
lies on a straight or diagonal line between two jump points, and the cost of that line is
the octile distance between them. The queue, the costs and the estimate are those of A*,
and the octile distance never overestimates, so the first time the goal is taken off the
queue its cost is the cheapest possible. Harabor and Grastien proved this in 2011 for
grids where diagonals may cut corners; the rule used here is the variant for grids where
they may not.

## Cost

In the worst case nothing is gained. Every cell can be a jump point, in a maze of
one-cell corridors for example, and then this is A* with extra work. The queue costs at
most what it costs A*, O(V log V) with at most eight neighbours a cell, and space is O(V).
The scans come on top: one expansion can scan a large part of the map, which gives the
bound O(V²), though maps that come near it are contrived.

On open maps the saving is in the queue. The final note of each input gives the count for
A* with the same steps, costs and estimate on the same map.

| Input | Jump point search: taken off the queue | Scanned | A*: taken off the queue |
| --- | --- | --- | --- |
| **A wall to go round** | 5 | 112 | 41 |
| **Open field** | 3 | 100 | 11 |
| **Six rooms** | 14 | 93 | 66 |
| **No route** | 5 | 67 | 72 |

Read the middle column too. The scans visit most of the map, and a cell can be scanned
again from another direction or another jump point; the screen colours it once. What makes
the trade worthwhile is that scanning a cell is two or three look-ups in an array, while a
cell in the queue costs a push, a pop, and a write to the cost and parent tables for each
of up to eight neighbours. Harabor and Grastien, who introduced the method, reported
speed-ups of an order of magnitude over A* on maps from games.

**Open field** is A* at its best: the estimate is exact, the ties happen to fall the right
way, and it takes off only the 11 cells of one best path. Even then it pushed the
neighbours of every one of them. Had the ties fallen the other way, it could have expanded
every cell that lies on any best path, and in an open field that is a wide band of them.

## Pitfalls

- **Using it where steps have different costs.** The whole argument is that paths with
  the same steps in a different order cost the same. With mud, roads or one-way cells that
  is false, and the cells that were skipped may hide the best path.
- **Mixing the two corner rules.** If diagonals may cut corners, a forced neighbour is the
  cell diagonally ahead, past a wall beside the line. If they may not, it is the cell
  beside the line whose neighbour behind is wall, as here. The scan, the list of
  directions and the test for a legal step must all follow the same rule.
- **Treating the parent of a cell as its neighbour.** Parents are jump points, many cells
  away. The cells between have to be filled in when the path is read back, and the cost
  between two jump points is the octile distance, not one step.
- **Forgetting the straight scans on a diagonal.** Without them the diagonal walks past
  the row or column where the path has to turn, as it would past (1, 6) in **Open field**.
- **Manhattan distance as the estimate.** With diagonal steps it overestimates, and the
  path found may not be the cheapest.
- **Expecting fewer cells to be touched.** It touches more than A*, as the table shows.
  Measure time, not the size of the queue.

## In practice

Jump point search is used for the grid maps of games and for robots that plan on an
occupancy grid. It needs no preparation and no extra memory, so it works on maps that
change while the game runs.

Faster variants exist. Reading the map as rows of bits lets a scan test a machine word of
cells at a time. JPS+ stores, for every cell and direction, how far the next jump point is,
so a scan becomes a single look-up; the price is recomputing when the map changes.

Compare this topic with A*. That topic moves in four directions with the Manhattan
distance, and its **Open field**, wall and **No route** maps are used again here. On the
wall map, A* expands most of the cells left of the wall before it finds the way round.
Jump point search covers the same ground with scans and takes five cells off its queue.

Where costs vary from cell to cell, use plain A*. On road networks, which are not grids,
the speed comes from preprocessing instead, with contraction hierarchies or landmarks.
When paths should not be tied to eight directions at all, any-angle planners such as
Theta* are the usual choice.
