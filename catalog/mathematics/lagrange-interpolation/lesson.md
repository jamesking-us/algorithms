## The idea

Given `n` points with different `x` values, there is exactly one polynomial of degree at
most `n − 1` that passes through all of them: two points fix a line, three a parabola, and
so on. Lagrange's form builds it directly, without solving any equations.

For each point `i`, the basis polynomial `Lᵢ(x)` is the product of `(x − xⱼ) / (xᵢ − xⱼ)`
over every other point `j`. It is 1 at `xᵢ`, because each factor is 1 there, and 0 at
every other node, because one factor is 0 there. So `yᵢ · Lᵢ(x)` passes through the `i`-th
point and through zero at all the others, and the sum of these terms passes through every
point:

`p(x) = y₀ · L₀(x) + y₁ · L₁(x) + … + yₙ₋₁ · Lₙ₋₁(x)`

The plane shows the points `P0`, `P1`, …. The point being processed is highlighted. The
curve for its term, `yᵢ · Lᵢ(x)`, is drawn as the newest term, and the interpolant, the sum
of the terms so far, is redrawn after each one. The finished points turn green. Watch the
newest term: it passes through its own point and crosses height zero exactly above every
other node.

## Why it works

Every term vanishes at every node but its own, so at node `xₖ` the sum is
`yₖ · 1 + 0 + … + 0 = yₖ`. Each `Lᵢ` is a product of `n − 1` linear factors, so the sum has
degree at most `n − 1`. And if two such polynomials passed through the same `n` points,
their difference would have degree at most `n − 1` and `n` roots, which only the zero
polynomial has. The interpolant is unique.

**Three points: a parabola** fits (0, 1), (1, 3) and (3, 2). The three terms are
parabolas that each pass through one point and through zero below the other two; their sum
is `−5/6 x² + 17/6 x + 1`, and the interpolant visibly bends from one parabola to the next
as each term is added. **Six points** builds a degree-5 curve the same way. Partial sums
pass through the points processed so far and through zero below the rest, so the
interpolant only reaches all six points when the last term is in.

## Cost

Evaluating one basis polynomial at one `x` takes `n − 1` factors, so `p(x)` directly costs
`O(n²)` operations per point evaluated. Drawing the curve here evaluates it at 81 sample
points.

The barycentric form rewrites the same polynomial so that `O(n²)` work is done once, to
compute a weight per node, and each further evaluation costs `O(n)`. Adding a new point
costs `O(n)` to update the weights. Newton's divided differences give the same polynomial
in a form that also accepts new points cheaply.

## Pitfalls

- **Runge's phenomenon.** **Runge's function at 11 equally spaced points** interpolates
  `1 / (1 + 25x²)` on `[−1, 1]`, a smooth bump drawn in blue. The interpolant of degree 10
  matches it in the middle but swings wildly near the ends. At `x = ±0.945` it reaches
  1.95 where the function is only 0.043: the largest error is 1.908. More equally spaced
  points make it worse, not better: the swings grow without limit as the degree rises.
- **Choosing the nodes.** **Runge's function at 11 Chebyshev points** uses the same
  function and degree, but places the nodes at `−cos((2k + 1)π / 22)`, crowded towards the
  ends of the interval. The largest error falls from 1.908 to 0.109, and adding nodes
  keeps reducing it. Chebyshev points are the standard choice whenever the nodes can be
  chosen.
- **Extrapolation.** Outside the range of the nodes the polynomial is controlled by
  nothing, and its high-degree terms take over quickly.
- **Repeated `x` values.** Two points with the same `x` make `xᵢ − xⱼ` zero. With different
  `y` values there is no function through them at all.
- **Noisy data.** An interpolant goes through every point, noise included. For measured
  data, a least-squares fit of low degree, or a spline, is usually better.

## In practice

High-degree interpolation through equally spaced data is rarely used. Instead, splines join
low-degree pieces (cubic splines are the usual choice in plotting, CAD and animation), and
methods such as Chebfun represent smooth functions by their values at Chebyshev points,
evaluated with the barycentric formula. Lagrange interpolation underlies the numerical
methods built from it: Simpson's rule integrates a three-point interpolant, and many
differential-equation solvers extrapolate polynomials through earlier steps. In
cryptography, Shamir's secret sharing hides a secret as the value at 0 of a polynomial,
and any `k` shares rebuild it by Lagrange interpolation over a finite field.
