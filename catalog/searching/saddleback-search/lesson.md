## The idea

Every row of the matrix rises from left to right and every column rises from top to bottom.
Binary search does not apply directly, because the matrix is not one sorted list. But one
corner is special: the **top-right** value is the largest in its row and the smallest in its
column.

Compare it with the target. If it is larger, everything below it in that column is larger
still, so the whole **column** is ruled out and the search moves one step left. If it is
smaller, everything to its left in that row is smaller still, so the whole **row** is ruled out
and the search moves one step down. The grey cells are the ones ruled out; the search always
stands at the top-right corner of what is left.

## Why it works

The statement that stays true is: **if the target is in the matrix, it is in the rows from `r`
down and the columns from `c` leftwards.** At the start that is the whole matrix.

The current cell `(r, c)` is the top-right corner of that region. If it is larger than the
target, so is every cell below it, because columns rise, and column `c` can go. If it is smaller,
so is every cell to its left, because rows rise, and row `r` can go. Each step removes a row or
a column, so the region is empty after at most `rows + cols − 1` steps, and then the target is
not there.

## Cost

At most `rows + cols − 1` comparisons, `O(rows + cols)`, with no extra memory. On this 5 by 6
matrix that is at most 10. **Bottom-left: the longest walk** takes all 10, and so does
**Not in the matrix**. **Larger than everything** goes straight down the last column, ruling out
one row per step, and takes 5.

Binary searching each row separately costs `O(rows · log cols)`, which is better only when the
matrix is very wide and short. No method can beat `O(rows + cols)` in general: the cells on the
anti-diagonal are unordered among themselves, and any of them could be the target.

## Pitfalls

- **Starting at the wrong corner.** From the top-left, both directions lead to larger values, so
  a comparison tells you nothing about which way to go. The bottom-left corner works just as
  well as the top-right, with the roles of rows and columns swapped.
- **Requiring strict order.** Equal neighbours are fine; the argument only needs "never
  decreasing".
- **Walking off the edge.** Stop as soon as `r` reaches the last row or `c` goes below zero.

## In practice

The name comes from David Gries, and Richard Bird later studied faster variants for wide
matrices. The same staircase walk counts how many entries are at most `x` in `O(rows + cols)`,
which, combined with binary search on `x`, finds the `k`-th smallest entry of a sorted matrix.
**Two pointers** on a sorted array is saddleback search in disguise: the sums `a[i] + a[j]` form a
matrix sorted along rows and columns, and moving `left` or `right` rules out a row or a column
of it. Matrices of this shape also appear as Young tableaux in combinatorics.
