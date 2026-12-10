## The idea

To solve `Ax = b`, solve each equation for its own unknown,

`x_i = (b_i − Σ_(j≠i) a_ij · x_j) / a_ii`,

and repeat, hoping that the guesses settle on the solution. Two classic methods differ in
one detail:

- **Jacobi** computes every new `x_i` from the values of the previous sweep, and only then
  replaces them all.
- **Gauss-Seidel** writes each new `x_i` at once, so the equations after it in the same
  sweep already use it.

The table `x` holds the current guess of each method side by side, both starting from the
same values; the grid `equations` shows `A` with `b` as its last column. Watch the reads in
a sweep: Jacobi's come from cells that have not changed yet, Gauss-Seidel's include cells
written moments before. The chart plots each method's residual, the largest amount by which
any equation is still off, `max |b_i − (Ax)_i|`. A method that gets below the tolerance turns
green; one that runs out of sweeps turns grey.

## Why it works

Split `A` into its diagonal `D`, the part below it `L` and the part above it `U`. Jacobi is
`x ← D⁻¹(b − (L + U)x)` and Gauss-Seidel is `x ← (D + L)⁻¹(b − Ux)`. Either way the error
`e = x − x*` is multiplied by a fixed matrix `M` at each sweep, so it shrinks to zero exactly
when every eigenvalue of `M` is smaller than 1 in size. The largest such size, the spectral
radius, is the factor by which the error shrinks per sweep in the long run.

Two conditions guarantee convergence. If `A` is **strictly diagonally dominant**, each
`|a_ii|` larger than the sum of the other sizes in its row, both methods converge. If `A` is
**symmetric positive definite**, Gauss-Seidel converges, and Jacobi may not.

**Three equations, diagonally dominant** has 4 on the diagonal and −1 elsewhere. Jacobi's
residual halves each sweep (9, 3.25, 1.31, 0.58, …) and Gauss-Seidel's roughly quarters,
so Gauss-Seidel reaches 0.0001 after 10 sweeps and Jacobi after 16. Both approach the
solution `(1, 2, 3)`.

**Two equations: the paths on the plane** draws each equation as a line; the solution is
where they cross. Gauss-Seidel moves one unknown at a time, first horizontally onto the line
of equation 1, then vertically onto the line of equation 2, a staircase into the corner.
Jacobi moves both at once, diagonally, and lands on neither line.

## Cost

A sweep costs one pass over the matrix: `O(n²)` for a dense matrix and `O(nnz)` for a
sparse one with `nnz` nonzero entries, which is the reason to iterate at all. `k` sweeps
cost `O(k · n²)`, and `k` grows with the spectral radius: gaining `d` digits takes about
`d / log₁₀(1/ρ)` sweeps. Memory is a few vectors: Gauss-Seidel overwrites its vector in
place, while Jacobi needs a second one for the new values. Elimination costs `O(n³)` once,
so iteration wins for large sparse systems that converge quickly.

## Pitfalls

- **Assuming Gauss-Seidel is just faster.** **Symmetric positive definite: Gauss-Seidel
  converges, Jacobi does not** uses 5 on the diagonal and 3 elsewhere, which is not
  diagonally dominant. Jacobi's matrix has an eigenvalue −1.2, so its residual grows by
  about 1.2 per sweep, from 24 to 407 after 16 sweeps, while its guesses swing in sign.
  Gauss-Seidel, guaranteed to converge for this matrix, reaches the tolerance after 13
  sweeps.
- **Row order matters.** **The first system with its rows in another order: neither
  converges** contains the same three equations as the first input, listed so that the −1
  entries land on the diagonal. The solution is the same, but now each equation is solved
  for the wrong unknown, and both residuals explode: 9, 37, 156, … for Jacobi and 9, 40,
  110, 2040, … for Gauss-Seidel. Reordering rows (or columns) to put large entries on the
  diagonal is often all it takes.
- **A zero on the diagonal** makes the update divide by zero. Reorder first.
- **Stopping on small changes.** A sweep that changes `x` very little does not mean `x` is
  close when convergence is slow; check the residual, as here.

## In practice

Jacobi's updates are independent of each other, so it parallelises perfectly, which makes it
the basis of smoothers on GPUs. Gauss-Seidel is inherently sequential within a sweep, but
the red-black ordering of a grid, which updates alternate points in two half-sweeps, recovers
parallelism. Both are rarely used alone today: they remove high-frequency error quickly and
low-frequency error slowly, so multigrid methods use a few Gauss-Seidel sweeps as a smoother
on each level of a hierarchy of grids. Successive over-relaxation (SOR) extrapolates each
Gauss-Seidel step by a factor `ω` between 1 and 2 and can be far faster. For symmetric
positive definite systems, the conjugate gradient method is usually the first choice.
