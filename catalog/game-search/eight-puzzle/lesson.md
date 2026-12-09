## The idea

The eight puzzle is a 3 by 3 frame holding eight numbered tiles and one empty space. A move
slides a tile next to the space into it. The aim is to reach the order 1 to 8, row by row,
with the space in the bottom-right corner, in as few moves as possible.

Every arrangement is a state, and every slide an edge of cost 1, so this is a shortest-path
problem on a graph that is never written down: the neighbours of a board are generated when
it is expanded. A* searches it. It keeps an open list of boards ordered by

`f = g + h`

where `g` is the number of moves made to reach the board and `h` is an estimate of the moves
still needed. It always expands the board with the smallest `f`. Two estimates are compared.
*Manhattan distance* adds up, for every tile, how many rows and columns it is from its home.
*Misplaced tiles* counts the tiles that are not at home.

On screen, the grid `board` shows the board being expanded. The priority queue `open` holds
the boards waiting to be expanded, each written as one number that reads the tiles row by
row with 0 for the space, so the goal is 123456780; the priority beside it is `f`. The
variables show `moves made` (`g`), `estimate left` (`h`) and how many boards have been
`expanded`. When the goal is expanded, the solution is replayed from the start, one slide at
a time, with the tile that just moved highlighted.

## Why it works

Both estimates are admissible: they never exceed the true number of moves. Each move slides
one tile by one square, so it can reduce the total Manhattan distance by at most 1, and it
can bring at most one misplaced tile home. With an admissible estimate, A* expands the goal
only when no open board could lead to a shorter solution, so the first solution found is
optimal. A board can be put on the open list more than once, when a shorter way to it is
found; the older entry is simply skipped when it is popped, because the board has already
been expanded.

**Two moves from home** is solved after expanding three boards: the start, the board one
slide closer, and the goal. In **Ten moves, estimated by Manhattan distance**, the
Manhattan distance of the start is 10, exactly the length of the best solution, and the
estimate stays exact along that path. A* therefore never needs to look away from it: it
expands 11 boards, the start and one for each of the 10 moves.

## Cost

There are 9! = 362,880 arrangements, and exactly half of them can be reached from any given
board, so the reachable state space has 181,440 boards; every one has two to four neighbours.
The number of boards A* expands depends on the estimate: the closer it is to the truth, the
fewer boards have `f` below the length of the solution. **The same board, estimated by tiles
out of place** starts with an estimate of 7 for a 10-move problem. Many boards then look as
promising as those on the best path, and A* expands 29 boards instead of 11. An estimate that
is never smaller than another admissible one, as Manhattan distance never is than misplaced
tiles, never makes A* expand more boards, apart from differences in how ties are broken. Memory is the problem in larger puzzles: every
generated board is stored, which for the fifteen puzzle (over 10^13 states) is far too many.

## Pitfalls

- **Half of all boards have no solution.** Read the tiles row by row and count the pairs that
  are in the wrong order. A slide along a row does not change the reading order; a slide
  along a column moves one tile past two others, which changes the count by 0 or 2. The
  parity never changes, and the goal has no such pairs, so a board with an odd count cannot
  be solved. **Two tiles swapped** shows the count, with the tiles of every out-of-order pair
  marked: there is one pair, 2 and 1. Without this check, A* would expand all 181,440
  reachable boards before reporting failure.
- **Do not count the space.** Including the space in Manhattan distance or in the count of
  misplaced tiles makes the estimate exceed the true cost on some boards, and the solution
  found may no longer be the shortest.
- **Skip boards already expanded.** Without the check when a board is popped, stale entries
  are expanded again and their neighbours regenerated, which costs time and can show the
  same board twice.
- **Ties.** Boards with equal `f` are taken in order of their numbers here. A different tie
  rule, such as preferring larger `g`, changes how many boards are expanded but not the
  length of the solution.

## In practice

The sliding-tile puzzles are the standard test problems for heuristic search. The fifteen
puzzle is solved optimally by IDA*, which repeats a depth-first search with an increasing
bound on `f` and so needs almost no memory, combined with pattern databases: precomputed
exact costs for subsets of the tiles, which give much better admissible estimates than
Manhattan distance. The same ingredients, a state graph generated on demand, an admissible
estimate, and duplicate detection, are used in route planning, robot motion planning and
puzzle solvers of every kind.
