## The idea

A chess queen attacks along her row, her column and both diagonals. The task is to stand
`n` queens on an `n` by `n` board so that none attacks another.

Every row must hold exactly one queen, so work down the board a row at a time. In the
current row, try the squares from left to right. A square attacked by a queen above is
skipped. On the first free square, place a queen and move on to the next row.

If a row has no free square left, an earlier choice was wrong. Go back to the row above,
take its queen off the board, and try the next square there. This is **backtracking**.

A `1` on an orange square is a queen. Grey squares in a row have been ruled out for the
queens that stand above it. When the search gives up on a row it wipes the row clean before
going back up. A `0` is left wherever a queen once stood and was taken back. The call stack
has one frame per row, and when the last row is filled the queens turn green.

## Why it works

Whenever `place(row)` is called, the queens in the rows above attack nobody. A queen is only
ever added on a square that none of them attacks, so that stays true all the way down, and
reaching the row past the last one means the board is a solution.

The search skips only squares where a queen would be attacked, and no solution can contain
such a square. Everything else it tries, in order. So `place(row)` returns false only when
the queens above cannot be completed in any way, and taking the last one back loses nothing.

## Cost

Placing one queen per row with no checking gives `nⁿ` boards: 16,777,216 for `n = 8`.
Backtracking never looks at most of them, because a clash in the first few rows discards
everything below. **8 queens** places 113 queens and takes 105 of them back before eight
stay.

How much work it takes depends on luck with the order. **5 queens** never takes a queen
back. **6 queens** places 31. And with this simple left-to-right order the work explodes as
the board grows: 20 queens take 199,635 placements, 22 queens take 1,737,188.

The memory is small: one frame and one queen per row.

## Pitfalls

- **Forgetting to undo.** The queen, and any bookkeeping that goes with her, must be removed
  before the next square is tried.
- **Slow attack checks.** This version compares a square with every queen above it. Three
  arrays of flags, for columns, for `row + col` and for `row - col`, answer in one step.
- **Boards with no solution.** For `n = 2` and `n = 3` the search tries everything and ends
  with an empty board.
- **Counting every solution** takes far longer than finding the first: there are 92 for
  `n = 8`. Half of them are mirror images, which a counter can skip.

## In practice

N-Queens is the standard first example of backtracking, and the same skeleton of "choose,
go deeper, undo" solves Sudoku, crosswords, map colouring and scheduling. Real constraint
solvers add two things: they rule out squares ahead of time instead of discovering clashes
late, and they choose the most constrained row first. If only one solution is needed, there
are formulas that write one down directly for any `n` of 4 or more.
