## The idea

A system of linear equations is easy to solve when it is triangular: the last equation has
one unknown, the one above it has two, and so on. Gaussian elimination turns any system into
a triangular one without changing its solutions.

The `matrix` holds one equation per row. The columns are the coefficients of the unknowns
and, under `=`, the right-hand side. The first row of **Three equations** reads
`4x + y − z = 3`.

The work goes column by column. For column `k`:

1. **Choose a pivot.** The entries of the column on and below the diagonal flash in turn.
   The one largest in size is the pivot. If it is not already on the diagonal, its row is
   swapped with row `k`, and the caption says so. The pivot turns pink.
2. **Clear the column below it.** Each lower row is combined with the pivot row so that its
   entry under the pivot becomes 0.

When every column is done, the entries below the diagonal are all 0. **Back-substitution**
then reads the unknowns off from the bottom. In **Three equations** the last row says
`126z = 378`, so `z = 3`. The row above says `18y + 6z = 54`, and with `z` known, `y = 2`.
Each diagonal cell turns green as its unknown appears among the variables.

Ordinary elimination subtracts a fraction of the pivot row, and fractions appear at once.
This version keeps every entry a whole number. A lower row is replaced by

`(pivot × row − entry under the pivot × pivot row) ÷ previous pivot`,

where the previous pivot is 1 in the first column. The division always comes out exactly.
The answers are shown as exact fractions: choose **A zero on the diagonal** to get `8/9`,
`14/9` and `11/9`.

## Why it works

Three operations leave the set of solutions unchanged: swapping two equations, multiplying
an equation by a non-zero number, and adding a multiple of one equation to another. Each can
be undone by an operation of the same kind, so no solution is gained or lost. Every step
above is a combination of these.

Clearing column `k` uses only rows whose first `k` entries are already 0, so the zeros made
earlier stay. After the last column the matrix is triangular.

Why the division is exact is less obvious. Bareiss showed that every entry this method
produces is a determinant of a square block of the original matrix. A determinant of whole
numbers is a whole number, so nothing is ever rounded and the entries stay moderate in
size. In particular the last pivot is the determinant of the coefficients, give or take a
sign for each swap: 126 in **Three equations**.

## Cost

Clearing column `k` updates about `(n − k)²` entries, so elimination takes about n³/3
updates, and back-substitution about n²/2 more: **O(n³)** time. The work is done in place:
**O(n²)** space.

The Reads counter shows the growth: 34 for three equations, 70 for four.

## Pitfalls

- **A zero on the diagonal.** The first equation of **A zero on the diagonal** has no `x`,
  so it cannot be used to clear `x` from the others, and without a row swap the method
  breaks down. A second swap follows in the `y` column, where 4 is larger than 2.
- **No single solution.** In **An equation that adds nothing** the third equation is the sum
  of the first two. When the `z` column is reached there is nothing but 0 on and below the
  diagonal, and the cell turns grey. The last row has become `0 = 0`, so there are
  infinitely many solutions. Had its right-hand side been non-zero the equations would
  contradict each other and there would be none. This version reports only that there is not
  exactly one.
- **Floating point.** Most code uses floating-point numbers and ordinary elimination. There
  a small pivot magnifies rounding errors, which is the real reason to choose the largest
  one: with exact numbers any non-zero pivot would do. Even so, the answer to an
  ill-conditioned system can be badly wrong, and a pivot should be compared with a
  tolerance, never with exact zero.
- **Exact numbers grow.** Multiplying rows through to avoid fractions, without the division,
  roughly doubles the number of digits at every column. With the division the entries
  still grow, more slowly, and a larger system needs integers of unlimited size.
- **Computing the inverse.** Solving `Ax = b` by inverting `A` first does more work and loses
  more accuracy than elimination.

## In practice

Numerical libraries solve dense systems by LU factorisation, which is this elimination with
the multipliers kept. A factorisation costs O(n³) once, and then each new right-hand side
costs only O(n²). LAPACK's routine for it is behind `numpy.linalg.solve` and MATLAB's
backslash, with the same partial pivoting.

Very large systems are usually sparse. Sparse solvers choose pivots that create few new
non-zero entries, and iterative methods such as conjugate gradients avoid elimination
altogether.

Computer algebra systems use the fraction-free form shown here when the answer must be
exact. The same elimination over the two-element field, where adding is XOR, is used in
error-correcting codes and in cryptanalysis.
