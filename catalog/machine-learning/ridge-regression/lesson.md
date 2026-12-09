## The idea

Least squares chooses the coefficients that make the squared misses on the training points
as small as possible. With many coefficients, such as a polynomial of degree 7 fitted to
ten points, it bends the curve wildly to pass near every point and uses huge coefficients
that cancel each other out. **Regularisation** adds a price on large coefficients, scaled
by a number **lambda**:

- **Ridge**: minimise ½·Σ(miss²) + ½·lambda·Σ w_j². This has an exact answer: solve
  (XᵀX + lambda·I)·w = Xᵀy, a small linear system.
- **Lasso**: minimise ½·Σ(miss²) + lambda·Σ |w_j|. There is no formula; **coordinate
  descent** sets one coefficient at a time to its best value, with the others held fixed,
  and repeats until nothing moves.

The intercept w0 is not penalised, so a large lambda flattens the curve towards the mean of
y rather than towards zero.

On screen the plane holds the points and the **Fit**, redrawn for each lambda from the
smallest to the largest (powers of ten). The table holds one row of coefficients per lambda,
and the chart plots each coefficient w1 … w7 against log10 lambda, the **shrinkage path**.
Variables show the current lambda and the training error, the mean squared miss.

## Why it works

Adding lambda to the diagonal of XᵀX makes the system well-conditioned however many
features there are, so ridge always has one answer, and it pulls every coefficient towards
zero, the large wild ones most. The training error rises a little, but the curve stops
chasing the noise in individual points, and on new data that usually more than pays.

In **Ridge, degree 7: from wiggles to a flat line** lambda = 10⁻⁶ allows coefficients
around ±11 and a training error of 0.014. By lambda = 0.1 they are all below 2.1 in size
and the curve is smooth; by 100 they are all near zero, the fit is almost flat and the
training error is 0.68. On the chart every line heads smoothly towards zero.

The absolute value in the lasso has a corner at zero. When a coefficient's pull from the
data is weaker than lambda, its best value is exactly zero, not merely small: the
**soft-threshold** step. In **Lasso, degree 7: coefficients drop to exactly zero** one
coefficient is zero already at lambda = 0.001, three at 0.01, five at 0.1, and from lambda =
10 on all seven are zero and the fit is the flat mean. The lasso picks features as well as
shrinking them.

## Cost

| Measure | Cost |
|---|---|
| Ridge, one lambda | O(n · d²) to build XᵀX, plus O(d³) to solve |
| Lasso, one sweep | O(n · d) with the residuals kept up to date |
| Lasso sweeps | from a few to many thousands when features are strongly correlated |
| Memory | O(d²) for ridge, O(n + d) for the lasso |

Here d = degree + 1 coefficients and n points.

## Pitfalls

- **Scale the features first.** The penalty treats every coefficient the same, so a feature
  measured in large numbers is barely penalised. Here x lies in [−1, 1], which keeps every
  power of x on a comparable scale.
- **Choosing lambda.** The training error always rises with lambda, so it cannot choose.
  Use cross-validation: fit on part of the data, measure on the rest, and keep the lambda
  with the best held-out error.
- **More coefficients than points.** In **Five points, eight coefficients: only the penalty
  decides** infinitely many polynomials pass exactly through all five points; ordinary
  least squares has no unique answer, but ridge picks the one with the smallest
  coefficients, and the fit for small lambda goes through every point with a training error
  near zero.
- **Slow lasso convergence.** Powers of x are strongly correlated, and coordinate descent
  then zigzags; very small lambdas can need thousands of sweeps.
- **Correlated features under the lasso.** It tends to keep one of a correlated group and
  drop the rest, somewhat arbitrarily. The **elastic net** mixes both penalties.

## In practice

Ridge regression appears whenever a linear model has many features: genomics, econometrics,
and as weight decay in neural networks, which is the same penalty under another name. The
lasso is used where a short list of features is wanted, as in compressed sensing and
selecting a few predictors from thousands. scikit-learn's Ridge, Lasso and ElasticNet,
R's glmnet and statsmodels all fit them; glmnet computes the whole shrinkage path at once,
starting from the largest lambda and warm-starting each fit from the previous one.
