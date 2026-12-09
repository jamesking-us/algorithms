## The idea

To find the lowest point of a function of one variable, without its derivative, keep a
**bracket** `[a, b]` that is known to contain the minimum and shrink it.

Evaluate the function at two interior points `c < d`. If `f(c) < f(d)`, the minimum cannot be
to the right of `d` (for a function with a single dip), so `d` becomes the new right end.
Otherwise `c` becomes the new left end. Each comparison throws away part of the bracket.

**Golden-section search** places the two points so that one of them can be reused. With
`φ = (1 + √5) / 2 ≈ 1.618`:

```
c = b − (b − a) / φ        d = a + (b − a) / φ
```

After the bracket shrinks, the surviving interior point sits exactly where the next step
needs one of its two points. So every step costs **one** new evaluation.

On screen the curve is drawn for the reader; the search sees only the values it asks for. The
bracket ends **a** and **b** are diamonds on the bottom edge, joined by the yellow bracket
line. The interior points **c** and **d** sit on the curve and are compared each step. The
chart below plots the bracket's width, and at the end the midpoint of the bracket is marked
as the answer.

## Why it works

Suppose the interior points are a share `r` of the bracket in from each end. Whichever end is
dropped, the new bracket has width `r` times the old one, and the kept point is now a share
`(1 − r) / r` from the new end. For it to be reusable that must again be `1 − r`, which gives
`r² = 1 − r`, so `r = 1/φ ≈ 0.618`. The golden ratio is not chosen for its beauty: it is the
only share that lets every step reuse a point.

So the width shrinks by the same factor, 0.618, at every step, which is what the width chart
shows: a smooth geometric decay that does not depend on the function at all.

**A parabola** is `x² − 2.6x + 2.19` on `[−1, 4]`. In 13 steps the bracket narrows from 5 to
under 0.01, for 15 evaluations in total, and the answer is 1.2997, against the true minimum at
1.3.

**A lopsided curve: steep on one side, flat on the other** is `0.5x⁴ − 2x + 1` on `[−1, 2]`.
Its minimum at `x = 1` is far from the middle of the bracket, and the curve is much flatter to
its left than to its right. It makes no difference: the bracket shrinks by the same factor
every step and ends at 1.0016.

**Two dips: not unimodal, so it finds the wrong one** is `x⁴ − 3x² + 0.6x` on `[−1.6, 2]`. It
has two minima: the lower one near −1.27 (value −3.0) and a higher one near 1.17 (value
−1.53). The very first comparison has `f(c) = −0.28` and `f(d) = −0.64`, so the search throws
away the left part of the bracket and with it the lower minimum. It then converges neatly to
1.17. The method only promises *a* minimum when the function has more than one.

## Cost

| Measure | Cost |
|---|---|
| Evaluations | 2 to start, then 1 per step |
| Steps to reach width ε | log(width / ε) / log φ, about 4.8 per factor of 10 |
| Memory | O(1) |

Bisection on the derivative halves the bracket each step, but needs the derivative. Ternary
search, which places points at thirds and reuses nothing, needs two evaluations per step to
shrink by 2/3.

## Pitfalls

- **Not unimodal.** With more than one dip in the bracket, the answer depends on the first
  comparisons, as in the two-dips input.
- **Tolerance too small.** Near a minimum the function is flat to second order, so the values
  at `c` and `d` differ only in the last digits. Below about the square root of machine
  precision (relative to the size of `x`) the comparisons are noise.
- **Recomputing both points.** Easy to do by accident, and it doubles the cost.
- **Drift.** Computing the new point from the old one repeatedly accumulates rounding; this
  version recomputes it from the current `a` and `b` each step.
- **No bracket.** The method needs `[a, b]` to contain the minimum; finding such a bracket is
  a separate step.

## In practice

Golden-section search is used for one-dimensional problems where evaluations are expensive
and no derivative is available: tuning one parameter of a simulation, a line search inside a
larger method, or finding the peak of a measured response. Brent's method, the default in
many libraries (`scipy.optimize.minimize_scalar`, `fminbnd` in MATLAB), combines golden-section
steps with parabolic interpolation: it fits a parabola through three points and jumps to its
bottom when that looks safe, and falls back on golden-section steps when it does not.
