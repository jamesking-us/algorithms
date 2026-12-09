## The idea

A random number generator produces uniform numbers: every value between 0 and 1 is equally
likely. Simulations often need normally distributed numbers instead, clustered around 0 in
the familiar bell curve. The Box-Muller transform turns two independent uniform numbers
`u1` and `u2` into two independent standard normal numbers `z0` and `z1`:

`radius = √(−2 ln u1)`, `angle = 2π · u2`,
`z0 = radius · cos(angle)`, `z1 = radius · sin(angle)`.

The pair is read as a point in polar coordinates: `u2` picks a direction, uniformly around
the circle, and `u1` picks how far out to go.

The left plane shows each uniform pair `(u1, u2)` in the unit square; the right plane shows
the normal pair `(z0, z1)` it becomes. Both are coloured by `u2`, that is by the quarter
turn the angle falls in, so each horizontal band on the left becomes one quarter of the
plane on the right. The bars are a histogram of all the `z` values in twelve bins of width
0.5 from −3 to 3. At the end the variables give the sample mean and variance, which should
be near 0 and 1.

## Why it works

Two independent standard normal numbers have the joint density
`e^(−(z0² + z1²)/2) / 2π`, which depends only on the distance from the origin. So the angle
of the point is uniform on `[0, 2π)`, and independent of the distance. The squared
distance `r² = z0² + z1²` turns out to be exponentially distributed with mean 2:
`P(r² > s) = e^(−s/2)`. If `u1` is uniform, then `−2 ln u1` has exactly that
distribution, since `P(−2 ln u1 > s) = P(u1 < e^(−s/2)) = e^(−s/2)`. Choosing the distance
and angle this way therefore produces a point with the right joint density, and its two
coordinates are two independent normals.

**Twelve pairs, one at a time** shows the mapping slowly. The first pair is
(0.433, 0.746): radius 1.29, angle 0.746 of a full turn, pointing nearly straight down, so
the normal pair is (−0.03, −1.29). The second is (0.029, 0.444): `u1` is small, so
`−2 ln u1` is large and the point lands far out, at (−2.50, 0.91). Values of `u1` near 1
land near the origin; only the few near 0 reach the tails.

**Seventy pairs** draws 140 samples. The histogram rises from 3 and 2 in the outermost
left bins to 24 and 26 just right of 0, then falls again: a rough bell. The mean is
−0.038 and the variance 1.012. **Seventy pairs, another seed** gives a different rough bell
with mean 0.037 and variance 1.151. Both are typical scatter for 140 samples; the shape
only becomes smooth with thousands.

## Cost

Each pair of normal numbers costs two uniform numbers, one logarithm, one square root and
one sine and cosine, a constant amount of work. Generating `n` numbers is `O(n)`, with
nothing kept between pairs here. The sine and cosine are the expensive part; often they
are computed together.

## Pitfalls

- **`ln 0`.** If `u1` can be exactly 0, the radius is infinite. Generators usually return
  values in `[0, 1)`, so this code uses `1 − next_double()`, which lies in `(0, 1]`.
- **Tails.** A generator with 53 random bits cannot produce `u1` smaller than about
  10⁻¹⁶, so `z` never exceeds about 8.6 in size. That is fine for most simulations but
  matters for rare-event estimates far out in the tail.
- **Correlated uniforms.** The proof needs `u1` and `u2` to be independent. Poor
  generators, such as a simple linear congruential generator used for consecutive values,
  put the pairs on a few curves in the normal plane.
- **Throwing one away.** Each call produces two normals; discarding the second halves the
  speed. Keep it for the next request.
- **Other means and spreads.** For a normal with mean `μ` and standard deviation `σ`, use
  `μ + σ · z`. The variance is `σ²`, not `σ`.

## In practice

Box-Muller is the textbook method and appears in many simple simulations and in GPU code,
where its fixed cost and lack of branches suit parallel hardware. The polar method of
Marsaglia avoids the sine and cosine by picking a random point inside the unit circle and
rejecting points outside it. Numerical libraries generally use the faster ziggurat
algorithm, which needs only a table lookup and a comparison for most samples: NumPy's
`Generator.standard_normal` does so. Normal samples drive Monte Carlo pricing in finance,
noise in signal processing and the random initial weights of neural networks.
