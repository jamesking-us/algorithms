## The idea

Newton's method follows the tangent of `f` down to the axis, which needs the slope `f′(x)`.
Often the slope is unknown or expensive. The secant method replaces the tangent with the
line through the last two points on the curve, a secant, and takes the place where that
line crosses the axis as the next estimate:

`x₂ = x₁ − f(x₁) · (x₁ − x₀) / (f(x₁) − f(x₀))`

Then it forgets `x₀` and repeats with `x₁` and `x₂`. Each step costs one new evaluation of
`f`.

The plane shows the curve, the axis and the estimates `x0`, `x1`, `x2`, … as points on the
curve. The highlighted line is the newest secant, drawn from the two points it passes
through down to the axis. The chart compares the size of `f` at each estimate, as a power
of ten, with bisection run from the same two starting points: −6 means `|f(x)|` is about
0.000001, and the horizontal axis counts evaluations of `f`, the honest measure of work.

## Why it works

Near a root a smooth curve is nearly straight, and the secant through two nearby points is
nearly the tangent. The closer the points, the better the line, and each new point is
closer than the last.

**The square root of 2** starts `x² − 2` from 1 and 2. The estimates are 1.3333, 1.4,
1.41463, 1.414211, 1.4142135621 and 1.4142135623730954, where `f` is 9 · 10⁻¹⁶, as good as
64-bit numbers allow, after 8 evaluations. On the chart the exponents go −0.65, −1.4,
−2.9, −5.2, −9.1, −15.1: each is about 1.6 times the last. Newton's method doubles the
digits per step; the secant method multiplies them by the golden ratio, 1.618…, because
its line is built from one old point as well as the new one. Bisection's line on the chart
falls steadily and is only at about 10⁻¹² after 40 evaluations.

**Wallis's cubic x³ − 2x − 5** is the equation Newton used to demonstrate his method. From 2
and 3 the secant method reaches the root 2.094551481542327 at `x7`, again after eight
evaluations.

## Cost

Each step evaluates `f` once, with a few arithmetic operations. Close to a simple root the
error is roughly `e_next ≈ C · e_now · e_previous`, which makes the number of correct
digits grow by a factor of about 1.618 per step. Reaching `d` digits takes about
`log_1.618 d` steps once the estimates are close: `O(log log(1/ε))` evaluations.

Per evaluation that is often faster than Newton's method. Newton gains a factor of 2 per
step but needs `f` and `f′` at each step; if the derivative costs as much as `f`, two
secant steps (a factor of 1.618² ≈ 2.6) cost the same as one Newton step.

There is no bound on the number of steps from a poor start, which is why the worst case
says the method may not converge.

## Pitfalls

- **Wandering.** **A cubic with a hump: the secants wander first** uses `x³ − 2x + 2` from
  −3 and 0. The root is near −1.769, but the line through the first two points sends the
  estimate to −0.29, onto the hump where the curve is nearly flat. From there the secants
  jump about between −2.6 and 3.1 and never settle; after 16 steps the code gives up.
  Bisection from the same two points, which do bracket the root, reaches 10⁻¹¹ in 42
  evaluations.
- **A level secant.** **Two starts at the same height** starts `x² − 2` from −1 and 1, where
  `f` is −1 at both. The line through them is horizontal and never meets the axis. The
  formula would divide by zero, so the method stops.
- **Nearly level secants.** A small `f(x₁) − f(x₀)` throws the estimate far away. The code
  gives up if an estimate passes 10⁶ in size.
- **Cancellation.** Near the root `f(x₁) − f(x₀)` is a difference of two tiny, nearly equal
  numbers, so it carries few correct digits. Stop on a tolerance before that happens.
- **No bracket.** Unlike bisection, the two points need not straddle the root, and the
  method does not keep them around it. That gives the speed and loses the guarantee.

## In practice

The secant step, with its cousin inverse quadratic interpolation, is the fast half of
Brent's method, the default bracketing root finder in many libraries
(`scipy.optimize.brentq`, Numerical Recipes' `zbrent`). Those
codes take a secant step when it stays inside a known bracket and bisect otherwise, which
keeps the speed shown here while removing the wandering. Spreadsheet goal-seek features
and many interest-rate solvers use secant steps because the function they solve has no
convenient derivative. With many variables the same idea becomes Broyden's method, which
updates an estimate of the matrix of derivatives instead of computing it.
