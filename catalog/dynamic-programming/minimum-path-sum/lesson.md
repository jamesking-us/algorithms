## The idea

Each cell of the `cost` grid has a price for passing through it. Starting in the top left
corner and moving only right or down, reach the bottom right corner as cheaply as possible.
The path's cost is the sum of every cell on it, both corners included.

A grid with `r` rows and `c` columns has C(r + c − 2, r − 1) such paths, far too many to try.
Instead, the `total` table records, for every cell, the cost of the cheapest path from the
top left corner **to that cell**. It is filled row by row, left to right:

- The corner costs just its own price.
- A cell in the top row can only be entered from the left, and a cell in the left column only
  from above.
- Any other cell is entered from above or from the left. Its total is its own price plus the
  smaller of those two totals.

The bottom right cell of `total` is the answer. To find the path, walk back from it, each time
to whichever of the cells above and to the left has the smaller total. The path turns orange
in both grids.

## Why it works

The last step into cell `(i, j)` comes from `(i−1, j)` or `(i, j−1)`. Whatever the cheapest path
to `(i, j)` is, the part of it before that last step is a path to one of those two cells, and
it must be a cheapest one; otherwise swapping in a cheaper one would make the whole path
cheaper. So

`total[i][j] = cost[i][j] + min(total[i−1][j], total[i][j−1])`,

with only one term on the top row and the left column. Both cells read come earlier in
row-by-row order, so they are already filled.

The walk back retraces the choice each cell made: the neighbour it took its minimum from has a
total exactly `cost[i][j]` smaller.

Choose **The cheaper first step leads somewhere dear**. A greedy walker that always steps to
the cheaper neighbour goes down first, because 1 is less than 2, and ends up paying 5 at the
bottom of the left column: 12 in all. The table knows that the top row is the cheap way, and
finds 9.

## Cost

There are r × c cells and each takes constant work: **O(rc)** time and space. Each row needs
only the row above, so one row, O(c), is enough if the path itself is not wanted; the costs
can also be overwritten in place.

## Pitfalls

- **Greedy fails.** Choosing the cheaper next cell looks only one step ahead.
- **The edges are special.** Cells in the top row and left column have only one way in. Treating
  the missing neighbour as 0 gives wrong answers; treating it as infinity works.
- **Only right and down.** If moves in all four directions are allowed, the cheapest path may
  go up or left, the table's order no longer works, and the problem becomes a shortest path
  in a graph: Dijkstra's algorithm on the grid.

## In practice

The same table shows up in **seam carving**, which resizes images by removing the cheapest
top-to-bottom path of pixels, in dynamic time warping for aligning two signals, and in the
edit distance and sequence alignment tables, which are minimum path sums over a grid whose
step costs depend on the characters.
