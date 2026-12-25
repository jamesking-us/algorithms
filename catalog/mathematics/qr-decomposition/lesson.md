## The idea

Every matrix `A` with independent columns can be written as `A = QR`, where the columns of
`Q` are orthonormal (length 1 and at right angles to each other) and `R` is upper
triangular. Gram-Schmidt builds `Q` one column at a time:

1. Scale the first column of `A` to length 1. That is `q₁`, and its length goes into `r₁₁`.
2. From every later column, subtract its component along `q₁`, the dot product `q₁ · a_j`
   times `q₁`. The dot products go into the first row of `R`.
3. What is left of the second column is perpendicular to `q₁`. Scale it to length 1 for
   `q₂`, record its length in `r₂₂`, subtract its direction from the later columns, and so on.

The grid `Q` starts as a copy of `A` and is turned into `Q` in place; finished columns turn
green. `R` fills row by row, with zeros below the diagonal from the start. At the end the
table `QᵀQ` holds the dot product of every pair of columns of `Q`: ones on the diagonal and
zeros elsewhere, the identity.

The other standard method, Householder reflections, reflects whole columns to zero out
everything below the diagonal and is more accurate in floating point. But it produces `Q`
only implicitly, as a product of reflections. Gram-Schmidt produces the orthonormal columns
themselves, one after another, so each step can be seen and checked on its own; that is why
this page uses it.

## Why it works

Each column of `A` is rebuilt from what was subtracted from it plus what was left:
`a_j = r₁ⱼq₁ + r₂ⱼq₂ + … + r_jj q_j`. Only the first `j` columns of `Q` appear, which is
why `R` is upper triangular, and putting the columns side by side is exactly `A = QR`.
Subtracting the component along `q_k` leaves a vector perpendicular to `q_k`, and later
steps subtract only directions perpendicular to `q_k`, so it stays perpendicular.

**Three columns** factors `[[12, −51, 4], [6, 167, −68], [−4, 24, −41]]`. The first column
has length 14, so `q₁ = (6, 3, −2)/7`; its dot products with the other columns are 21 and
−14. `R` comes out with whole numbers, `[[14, 21, −14], [0, 175, −70], [0, 0, 35]]`, and
`Q` has entries such as 6/7, −69/175 and −33/35. `QᵀQ` is the identity up to `6 · 10⁻¹⁶`.

**Two columns in the plane** draws the columns as arrows. `a₁ = (3, 4)` has length 5 and
shrinks to `q₁ = (0.6, 0.8)`. The component of `a₂ = (1, 3)` along it is 3, and removing it
leaves `(−0.8, 0.6)`, already of length 1 and at a right angle to `q₁`.

This is the **modified** form: as soon as `q_k` is known, its direction is removed from every
remaining column. The classical form instead takes each column in turn and subtracts its
components along all earlier `q`s, computed from the original column. In exact arithmetic
the two are identical. In floating point the modified form computes each dot product from a
vector that has already lost the earlier directions, so rounding errors are not carried
forward, and `Q` stays far closer to orthogonal for ill-conditioned matrices.

## Cost

For an `m × n` matrix, step `k` computes dot products with and updates `n − k` columns of
length `m`, about `2m(n − k)` operations each: `2mn²` in total, and `O(m · n)` memory for `Q`
and `R`. **Four rows, three columns: fitting a parabola** factors the matrix of a least-squares
fit of `y = c₀ + c₁t + c₂t²` to four points. Its `Q` has orthonormal columns (0.5 everywhere
in the first), and `R` has diagonal 2, √5 and 2.

## Pitfalls

- **Dependent columns.** **Dependent columns: the second is twice the first** leaves nothing
  of the second column once the first direction is removed: its length `r₂₂` is 0 and there
  is nothing to scale. This code stops when a length falls below 10⁻⁹; in floating point a
  column that should vanish is often 10⁻¹⁶ instead. Rank-revealing QR with column pivoting
  handles such matrices properly.
- **Classical Gram-Schmidt for nearly dependent columns.** It can lose orthogonality
  entirely. Use the modified form, re-orthogonalise once ("twice is enough"), or use
  Householder.
- **Forming `AᵀA`.** Least squares through the normal equations `AᵀAx = Aᵀb` squares the
  condition number. With `A = QR` the same problem is `Rx = Qᵀb`, solved by back
  substitution, without that loss.

## In practice

QR is the standard way to solve least-squares problems: LAPACK's `dgels` uses Householder QR.
(`numpy.linalg.lstsq` calls `dgelsd`, which uses the singular value decomposition instead.)
The QR algorithm for eigenvalues repeatedly factors `A = QR` and forms `RQ`, which converges
to a triangular matrix with the eigenvalues on its diagonal; it is behind every dense
eigenvalue routine. Gram-Schmidt itself, usually in the modified or re-orthogonalised form,
builds the orthonormal bases in Krylov methods such as Arnoldi and GMRES, where the vectors
arrive one at a time.