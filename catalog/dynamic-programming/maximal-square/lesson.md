## The idea

The **matrix** holds 0s and 1s. The task is to find the largest square block made only of 1s.

Instead of looking for squares directly, ask a smaller question about every cell: what is the
side of the largest all-1 square whose **bottom-right corner** is this cell? The answers go in
the **side** table, filled row by row, left to right. A 0 in the matrix gets 0. A 1 on the top
row or left column gets 1, because no bigger square fits there. Any other 1 reads three cells
that are already filled (the one above, the one to the left and the one diagonally above-left,
which flash as they are read) and gets one more than the smallest of them.

The `largest side` variable tracks the best so far. At the end the winning corner is marked in
the side table and the whole square is marked in the matrix. In **Four by five** it is the
2-by-2 block whose corner is in row 2, column 3.

## Why it works

Write `s[r][c]` for the side of the largest all-1 square ending at `(r, c)`. If the matrix
holds 1 there, then

`s[r][c] = 1 + min(s[r − 1][c], s[r][c − 1], s[r − 1][c − 1])`.

A square of side `k` ending at `(r, c)` contains three squares of side `k − 1`: one ending just
above, one just to the left and one diagonally above-left. So all three neighbours are at least
`k − 1`, and `s[r][c]` is at most one more than their minimum. Conversely, if all three are at
least `m`, the three squares of side `m` they guarantee, together with the cell itself, cover a
square of side `m + 1` ending at `(r, c)`. So the formula is exact.

The largest square in the matrix ends somewhere, so the largest entry of the table is the
answer.

## Cost

Each cell is filled once from three neighbours: **O(rc)** time. The table takes **O(rc)**
space, but each row only reads the row above, so two rows (or one row and a variable for the
diagonal) are enough. Checking every possible square directly would take `O(rc · min(r, c)²)`
or worse.

## Pitfalls

- **Taking the maximum, or the sum.** The minimum of the three is what matters. In **All 1s but
  the middle** the single 0 in the centre caps every square that would cover it: cells next to
  the hole stay small, and the answer is 2 although the matrix is 5 by 5.
- **Area versus side.** Many statements ask for the area; it is the side squared.
- **Edges.** The top row and left column have no three neighbours. Either special-case them,
  as here, or pad the table with a row and a column of zeros.
- **Rectangles are harder.** The same trick does not find the largest all-1 rectangle; that
  needs the histogram method with a stack, row by row.

## In practice

The recurrence is a standard interview problem, and a small example of a general idea: a
quantity defined over a region often has a dynamic program over the region's corner. Image
processing uses the same reasoning for the largest empty square in a mask, and a closely
related one, the summed-area table, answers rectangle sums in constant time. **Six by seven**
shows the typical case: stray 1s produce many 1s and 2s, and only the dense block in the middle
reaches 3, with three overlapping 3-by-3 squares; the first one found is kept.
