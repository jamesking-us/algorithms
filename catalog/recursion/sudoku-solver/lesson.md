## The idea

A Sudoku is solved when every row, every column and every box holds each digit once. The
solver does what a patient person with a pencil and an eraser could do.

Take the first empty cell in reading order. Try the digits from 1 upwards, skipping any that
already appears in the cell's row, column or box. Write the first digit that is allowed and
move on to the next empty cell. If a cell has no allowed digit, an earlier guess was wrong:
go back to the previous cell, erase it, and try its next digit.

Green cells are the given digits, which never change. A `0` is an empty cell. Orange cells
have been filled by the search, one call per cell, so the orange cells and the call stack
grow and shrink together. When a call gives up, its cell goes back to `0` and loses its
colour. When the last cell is filled the calls return one after another and their cells
turn green.

Start with **A 4×4 puzzle**: digits 1 to 4, boxes of 2 by 2, and few enough steps to follow
every one of them.

## Why it works

At every moment the digits on the grid break no rule, because a digit is only written after
its row, column and box have been checked. So a grid with no empty cell left is a solution.

The search is also exhaustive. In each cell it tries every allowed digit in turn, and a
digit that is not allowed cannot be part of any solution that keeps the earlier cells as
they are. So `solve` returns false only when the grid as it stands cannot be completed, and
erasing the last guess throws away nothing of value.

## Cost

With `m` empty cells there are at most `9ᵐ` ways to fill them, and in the worst case the
search visits a large share of them. In practice the rules cut off most branches after a
few cells.

How long a puzzle takes has little to do with how hard a person finds it. It depends on how
soon a wrong guess runs into a contradiction. The three large inputs all have 45 empty
cells. **9×9, hardly any backtracking** writes 54 digits and erases 9. **9×9, more
backtracking** writes 252 and erases 207. Puzzles built to defeat this cell order take
millions of steps.

The memory is one frame per empty cell.

## Pitfalls

- **Erase on the way back.** A digit left behind by a failed attempt blocks the correct
  digit somewhere else.
- **The order of the cells matters enormously.** Filling the cell with the fewest allowed
  digits first, instead of the next one in reading order, removes most of the backtracking.
- **A puzzle with no solution is the slowest case**: everything has to be tried before the
  search can say so.
- **Givens that already clash** are not noticed. Check the starting grid first.
- **Several solutions.** A badly made puzzle can have more than one. This solver stops at
  the first it finds.

## In practice

Fast solvers combine this search with reasoning: after each guess they work out everything
that now follows, and only guess again when stuck. Others restate the puzzle as an exact
cover problem and run Knuth's Algorithm X, or hand it to a SAT solver. The same pattern of
"guess, deduce, backtrack" runs timetabling, circuit checking and package dependency
resolution.
