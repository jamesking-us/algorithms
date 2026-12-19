## The idea

A grey image of m rows and n columns is a matrix of m·n numbers. The **singular value
decomposition** writes any such matrix as a sum of **rank-one layers**. Each layer is
σ·u·vᵀ: a column pattern u, a row pattern v, and a strength σ. Every row of a layer is the
same row pattern, scaled up or down by the column pattern. The layers come in order of
strength, σ₁ ≥ σ₂ ≥ …, and their patterns are at right angles to each other: each u is
orthogonal to every other u, and each v to every other v.

Keeping only the first k layers is a compressed image. It needs k·(m + n + 1) numbers, one u,
one v and one σ per layer, instead of m·n.

This page finds the layers one at a time:

1. **Power iteration** finds the strongest layer. Start from a random row pattern v and
   repeat v ← AᵀA·v, scaled back to length 1. Whatever the start, v turns towards the
   strongest row pattern, because AᵀA stretches that direction most. Then A·v = σ·u gives
   the strength and the column pattern.
2. **Deflation** removes that layer. Subtract σ·u·vᵀ from the matrix. What is left, the
   residual, has the second layer as its strongest, so the same steps find it.

Three planes show the work. The plane **image** is the original. **sum of layers** is the
picture rebuilt from the layers found so far, on the same grey scale. **residual** is what is
still missing, on a scale a quarter as wide so that small leftovers still show. Each row of
the table **layers** gives one layer's σ, the power iteration steps it took, the error of the
image rebuilt so far, and the numbers it takes to store.

## Why it works

AᵀA is symmetric. Its eigenvectors are the row patterns v, and its eigenvalues are σ². Write
the random start as a mix of these eigenvectors. Each multiplication by AᵀA scales the share of
layer i by σᵢ². After t steps the strongest share has grown by (σ₁/σ₂)²ᵗ relative to the
next, so v settles on the first row pattern. Subtracting that layer removes its direction from
AᵀA, and the next power iteration settles on the second.

The error column follows from orthogonality. The total squared brightness, Σ aᵢⱼ², equals
Σ σᵢ². Keeping k layers leaves exactly σ²ₖ₊₁ + σ²ₖ₊₂ + … in the residual. The
**Eckart–Young theorem** says that no other matrix of rank k comes closer. The first k layers
are the best possible k-layer image, not just a good one.

## Cost

One power iteration step multiplies by A and by Aᵀ, about 4·m·n operations. A layer takes
i steps, and the steps column shows how i varies. When two layers are almost equally strong,
σ₁/σ₂ is close to 1 and v settles slowly. So k layers cost about k·i·m·n. Library routines
compute the whole decomposition with orthogonal transformations, in about O(m·n·min(m, n)),
without depending on the gap between layers.

**A smooth hill: one layer holds almost all of it.** The image is a gentle bump. Its rows are
nearly the same shape, scaled, so one layer with σ = 52.7 already rebuilds it to within 7.8%
error from 29 numbers instead of 192. The next layers have σ under 3.

**A drawing of a house: seven layers rebuild it exactly.** The house is made of rectangles
and a stepped roof. The first layer is a blurry block with 38.5% error. The next layers add
the roof, the door and the windows. Seven layers leave nothing, because the drawing has rank 7:
every one of its rows is a mix of seven of them.

**A plus sign: two layers, and nothing is left.** A horizontal bar and a vertical bar are each
a rank-one picture, so two layers rebuild the sign exactly.

**Random noise: every layer matters, and storage outgrows the image.** Noise has no shared
pattern. The strengths fall off slowly, from 16.5 down to 8.0 after the first layer, and at
rank 8 the error is still 15.0%. By then the layers take 232 numbers, more than the 192
pixels themselves.

## Pitfalls

- **Close strengths.** When σ₁ ≈ σ₂, power iteration takes many steps, and the column of steps
  jumps. In the noise image, layer 8 needs 116 steps.
- **Error builds up.** Each layer is found from a residual that already holds the rounding
  error of the layers before it. For many layers, use an orthogonal method, such as the steps of
  **QR decomposition**, rather than repeated deflation.
- **Signs.** u and v can both be flipped without changing σ·u·vᵀ. Different libraries return
  different signs.
- **Unlucky start.** A start vector at right angles to the strongest pattern would never find
  it. A random start makes that practically impossible.
- **Not the best image compressor.** SVD finds the best low-rank picture under squared error.
  Real photo formats use fixed bases such as the discrete cosine transform instead, which need
  no stored patterns, and they shape the error to what eyes notice.

## In practice

The SVD sits under **principal component analysis**: centre the data, and its right singular
vectors are the principal directions. Recommender systems fill in a ratings matrix from a
low-rank approximation. Latent semantic analysis does the same for a word-by-document matrix.
Least squares solvers and pseudo-inverses use the SVD when the matrix is close to singular.
Large sparse problems use randomized or Lanczos methods, which, like **power iteration**, need
only products with A and Aᵀ.

Stand-ins: the images are small made-up drawings with grey levels 0 to 9, and each layer starts
from a random vector drawn from the input's seed.
