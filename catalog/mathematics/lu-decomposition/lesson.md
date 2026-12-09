## The idea

Gaussian elimination solves `Ax = b` by subtracting multiples of rows until the matrix is
upper triangular, then solving from the bottom up. LU decomposition does the same work but
keeps a record of it. The multipliers go into a lower triangular matrix `L`, with ones on
its diagonal, and what is left of `A` is an upper triangular matrix `U`. Then `A = LU`, or
`PA = LU` if rows were exchanged on the way, where `P` reorders the rows.

With the factors in hand, `Ax = b` becomes two easy triangular systems: `Ly = Pb`, solved
top row first (forward substitution), and `Ux = y`, solved bottom row first (back
substitution). The point is that the expensive part, the factoring, is done once and can be
reused for every right-hand side `b`.

The grid `U` starts as `A` and is reduced column by column; the pink cell is the current
pivot, and the entries below it are cleared to zero. The grid `L` receives each multiplier
in the place of the entry it cleared. The bars, `order`, hold the number of the original
equation now in each row. The table `vectors` shows `b`, then `Pb` (b in the new row
order), then `y` and finally `x`.

## Why it works

Clearing the entry in row `i`, column `k` subtracts `factor = U[i][k] / U[k][k]` times row
`k` from row `i`. Storing `factor` in `L[i][k]` records how to undo it: row `i` of `A` is
row `i` of `U` plus the stored multiples of the rows above. Written as matrices, that is
exactly `A = LU`.

**Three equations: no rows need swapping** factors `[[4, 1, −1], [2, 5, 1], [1, −2, 6]]`.
The multipliers 0.5 and 0.25 clear the first column, leaving 4.5 and −2.25 below; then
−0.5 clears the second. `U` has diagonal 4, 4.5 and 7, and `L` holds 0.5, 0.25 and −0.5
under its ones. Forward substitution turns `b = (3, 15, 15)` into `y = (3, 13.5, 21)`, and
back substitution gives `x = (1, 2, 3)`. The determinant comes for free: 4 · 4.5 · 7 = 126.

Partial pivoting chooses, in each column, the row with the largest entry in size, and swaps
it into the pivot position. **Three equations: pivoting swaps rows** starts with
`[[2, 1, 1], [4, −6, 0], [−2, 7, 2]]`. The 4 in row 2 is larger than the 2 in row 1, so the
rows are exchanged in `U`, in the filled part of `L` and in `order`, which becomes 2, 1, 3.
The final `U` is `[[4, −6, 0], [0, 4, 1], [0, 0, 1]]`, `Pb` is (−2, 5, 9) and `x` is
(1, 1, 2). Dividing by the largest available pivot keeps every multiplier between −1 and 1,
so rounding errors are not magnified as they pass from row to row.

## Cost

Factoring an `n × n` matrix takes about `2n³ / 3` floating-point operations: for each of
the `n` columns, every entry of the remaining block is updated. Each substitution takes
about `n²`. So solving with `k` different right-hand sides costs `2n³ / 3 + 2kn²`, instead
of `k` full eliminations. **Four equations** needs a row swap at each of its first three
columns, and its answer `x ≈ (1.0476, 1.6667, 3.0952, 3.6190)` is 22/21, 5/3, 65/21,
76/21 exactly. The factors take the same `n²` space as `A`; library routines store `L` and `U`
together in `A`'s own memory.

## Pitfalls

- **Singular matrices.** **A singular matrix: no pivot for the last column** uses
  `[[1, 2, 3], [2, 4, 7], [3, 6, 1]]`, whose second column is twice the first. Once the
  first column is cleared, the whole second column below the diagonal is zero, and no
  swap can find a pivot. The system has either no solution or infinitely many.
- **Testing for zero.** In floating point a column that should be zero is often 10⁻¹⁷
  instead. This code treats anything below `EPSILON` = 10⁻⁹ as zero. A tiny pivot that
  passes the test still produces enormous multipliers and a meaningless answer: an
  ill-conditioned matrix loses digits no matter how it is factored.
- **No pivoting.** A zero pivot stops elimination even when the matrix is fine, as in
  `[[0, 1], [1, 0]]`, and a small one wrecks accuracy. Always pivot unless the matrix is
  known to be safe, such as diagonally dominant or symmetric positive definite.
- **Swapping only `U`.** A swap must also exchange the multipliers already stored in `L`,
  and must be recorded in `P`, or the factors no longer multiply back to `PA`.
- **Computing the inverse.** Solving with the factors is faster and more accurate than
  forming `A⁻¹` and multiplying.

## In practice

LU with partial pivoting is the standard way to solve a dense square system. LAPACK's
`dgesv` (behind `numpy.linalg.solve`, MATLAB's backslash and R's `solve`) calls `dgetrf`
to factor and `dgetrs` to substitute, organised in blocks so that most of the work is
fast matrix multiplication. Circuit simulators and finite-element codes factor a matrix
once and reuse it for many right-hand sides, often with sparse variants that also choose
the order of the rows to limit fill-in. Symmetric positive definite matrices use the
Cholesky factorisation `A = LLᵀ`, which needs no pivoting and half the work.
