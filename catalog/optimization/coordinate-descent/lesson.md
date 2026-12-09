## The idea

Minimising a function of many variables is hard. Minimising it along one variable, with the
others held fixed, is often easy. **Coordinate descent** does only the easy thing, one
coordinate at a time: find the best `x` for the current `y`, then the best `y` for the new
`x`, then `x` again, and so on.

The function here is a quadratic bowl,

`f(x, y) = a·(x − cx)² + b·(y − cy)² + c·(x − cx)·(y − cy)`

and along one axis it is a parabola, so each line minimum has a formula. Holding `y` fixed,
the lowest point is at `x = cx − c·(y − cy) / (2a)`.

On screen the yellow line is the line being searched: horizontal on odd steps, vertical on
even ones. The point labelled **coordinate** jumps to the lowest point on it, leaving the
light blue staircase. For comparison, the point labelled **gradient** runs plain gradient
descent from the same start, moving both coordinates at once by a fixed share of the slope,
and leaves the orange trail. The chart plots both values, and each walker turns green when its
slope is below the tolerance.

## Why it works

Each step finds the exact minimum along its line, so the value can never go up. Every point
the staircase reaches has a zero slope along the axis it was just searched on, and the next
step fixes the other axis. When both slopes are zero at once, the point is the minimum.

How fast that happens depends on how the bowl is turned. The cross term `c` couples the
coordinates: with `c = 0`, the best `x` does not depend on `y` at all.

**A bowl aligned with the axes: one sweep** has `c = 0`. The first step finds the right `x`,
the second the right `y`, and coordinate descent is done in 2 steps. Gradient descent, with a
fixed rate, takes 12 steps to get its slope under the tolerance.

**A tilted bowl: a staircase** has a cross term. Fixing `x` moves the best `y`, and the
staircase spirals in: each step's improvement is a fixed fraction of the last. It settles in
12 steps; gradient descent needs 20.

**A narrow diagonal valley: tiny stairs** tilts a long, thin bowl at 45°. The valley runs
diagonally, but coordinate descent may only move along the axes, so each step crosses the
valley and gains very little along it. After 40 steps neither method has settled, though
coordinate descent is lower (0.0001 against 0.0046).

## Cost

| Measure | Cost |
|---|---|
| One coordinate step | one line search; here O(1) with a formula |
| One sweep over d coordinates | d line searches, often as cheap as one gradient |
| Memory | O(d) |
| Sweeps to reach ε | O(κ · log(1/ε)) for a quadratic, where κ measures how stretched it is |

The cheapness of each step is the point. When updating one coordinate costs much less than
computing the whole gradient, many cheap steps win.

## Pitfalls

- **Coupled variables.** As in the diagonal valley, strongly correlated variables make the
  steps tiny. Rotating or rescaling the problem helps.
- **Non-smooth functions.** On `|x − y|` coordinate descent can stop at a point where every
  axis direction goes uphill but a diagonal one goes down. It needs the function to be smooth
  or its non-smooth part to separate by coordinate, as with an L1 penalty.
- **No closed form.** When the line minimum has no formula, each step needs its own
  one-dimensional search, such as golden-section search.
- **Order.** Cycling through coordinates in a fixed order, as here, is simplest; random order
  often behaves better on large problems.

## In practice

Coordinate descent is the standard solver for the lasso and elastic-net regression (glmnet,
scikit-learn), where each coordinate update is a soft-threshold formula. Sequential minimal
optimisation (SMO), which trained support vector machines for years, updates two coordinates
at a time. Expectation-maximisation and alternating least squares for matrix factorisation
follow the same idea with blocks of variables instead of single coordinates.
