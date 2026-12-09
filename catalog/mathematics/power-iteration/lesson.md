## The idea

An eigenvector of a matrix `A` is a direction that `A` only stretches: `Av = λv`, where the
number `λ` is its eigenvalue. Power iteration finds the eigenvalue of largest size, the
dominant one, and its eigenvector, using nothing but multiplication by `A`.

Start from almost any vector `v`. Multiply it by `A`, rescale the result to length 1, and
repeat. After many steps `v` points along the dominant eigenvector. The Rayleigh quotient
`v · Av` then estimates the eigenvalue.

The plane shows the unit circle. The vector `v` is drawn from the origin, and the image
`Av` is drawn from the origin too, usually longer, since `A` stretches it. Rescaling `Av`
to length 1 gives the next point on the circle, labelled `v0`, `v1`, `v2`, …; earlier points
turn blue. The grid shows `A`, and the chart plots the Rayleigh quotient at each step
against a level line at the true dominant eigenvalue.

## Why it works

Write the start as a mix of eigenvectors: `v = c₁u₁ + c₂u₂`, with `|λ₁| > |λ₂|`. Each
multiplication by `A` scales each part by its own eigenvalue, so after `k` steps the mix is
`c₁λ₁ᵏu₁ + c₂λ₂ᵏu₂`. Relative to the first part, the second shrinks by the factor
`|λ₂ / λ₁|` per step. Rescaling only changes the length, so the direction turns towards
`u₁`.

**Eigenvalues 3 and 1** uses `[[2, 1], [1, 2]]` from (1, 0). The ratio is 1/3, and the
points march round the circle towards the diagonal, the eigenvector (1, 1)/√2, closing
most of the remaining angle at each step. The Rayleigh quotient goes 2, 2.8, 2.976,
2.9973, 2.99970: its error shrinks by about 9 per step, the square of the ratio. For a
symmetric matrix the Rayleigh quotient's error is the square of the vector's, so it is
accurate to twice as many digits. After 14 steps `v` has stopped turning and the estimate
is 2.999999999999213.

**A negative dominant eigenvalue: v flips** uses `[[−3, 1], [1, 1]]`, with eigenvalues
−1 − √5 ≈ −3.236 and −1 + √5 ≈ 1.236. Multiplying by a negative eigenvalue reverses the
eigenvector, so once `v` has settled, `Av` points the opposite way and the points
alternate between two ends of a diameter. The code measures how far `v` turned as the
smaller of the distances to `+Av` and `−Av` (both rescaled), so a flip counts as no
turning. The quotient goes 1, 0, −2, −3, −3.2, −3.23, … and reaches −3.2360679775.

## Cost

Each step is one matrix–vector multiplication, `O(n²)` operations for a dense `n × n`
matrix and `O(nnz)` for a sparse one with `nnz` nonzero entries, plus `O(n)` to rescale.
`k` steps cost `O(k · n²)` and only a few vectors of memory.

The number of steps depends on the gap between the eigenvalues. Gaining `d` digits takes
about `d / log₁₀ |λ₁ / λ₂|` steps, which is unbounded as the two sizes approach each
other, and if they are equal the method does not converge at all.

## Pitfalls

- **Close eigenvalues.** **Eigenvalues 2.5 and 2: slow** has ratio 0.8. The quotient
  creeps upwards, 2.25, 2.30, 2.35, 2.40, 2.43, …, and even with a looser tolerance it
  takes 25 steps to stop at 2.49999. Accuracy of 10⁻¹² would need about 65.
- **An unlucky start.** **A start with nothing along the dominant eigenvector** starts
  `[[2, 1], [1, 2]]` from (1, −1), which is itself an eigenvector, for eigenvalue 1. `Av`
  points the same way, `v` never turns, and the method stops at once and reports about 1,
  the wrong eigenvalue. In exact arithmetic the dominant part can never appear if it is
  absent at the start. Random starting vectors make this vanishingly unlikely.
- **Equal sizes.** If `λ` and `−λ` are both eigenvalues, or a complex pair is dominant, `v`
  keeps rotating or oscillating without settling. The step limit catches it.
- **Overflow.** Without rescaling, `Aᵏv` grows like `|λ₁|ᵏ` and overflows; with it, nothing
  grows.
- **Stopping on the quotient alone.** A quotient that has stopped changing may still be far
  from an eigenvalue when convergence is slow. Check how far `v` still turns, or the size
  of `Av − λv`.

## In practice

PageRank is power iteration on the matrix of links between web pages, whose dominant
eigenvector ranks the pages; the matrix is huge and sparse, so a method that only
multiplies is the natural choice. Principal component analysis needs the dominant
eigenvectors of a covariance matrix, and power iteration with deflation, or its block
form, finds the first few. Inverse iteration applies the same loop to `(A − σI)⁻¹` to find
the eigenvalue nearest a shift `σ`. Library eigensolvers, such as LAPACK's QR algorithm for
dense matrices and ARPACK's Lanczos and Arnoldi methods for sparse ones, are refinements
of this idea that find many eigenvalues at once and converge much faster.
