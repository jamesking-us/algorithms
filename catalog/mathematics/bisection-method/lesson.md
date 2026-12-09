## The idea

To find a root of `f`, an `x` where `f(x) = 0`, start from two points `a` and `b` where `f`
has opposite signs. A continuous curve that is below the axis at one end and above it at
the other must cross the axis somewhere in between. The interval `[a, b]` is a bracket
around a root.

Bisection evaluates `f` at the midpoint `m` of the bracket. Whichever half still has a
change of sign becomes the new bracket, and the other half is thrown away. Repeat until the
bracket is as narrow as needed.

The plane shows the curve and the axis. The points `a` and `b` sit on the curve at the ends
of the bracket, which is the highlighted stretch of the axis. The diamond `m` is the newest
midpoint. Each step draws the dropped half on the axis for a moment, then `a` or `b` moves
to `m`. The chart below plots the error bound, half the width of the bracket, as a power of
ten: −3 means the answer is within 0.001.

## Why it works

The bracket always holds a root, because at every step the half that is kept is the one
whose ends have opposite signs. The root is somewhere in `[a, b]` and `m` is the middle, so
`m` is never more than half the width away from it. Each step halves that bound.

**The square root of 2** finds the positive root of `x² − 2` from the bracket `[0, 2]`. The
midpoints are 1, 1.5, 1.25, 1.375, 1.4375, 1.40625, … and after 15 of them `m` is
1.4142456, within 0.00006 of the bracket's root, as promised. The chart is a straight line
falling by 0.3 per step, since halving the bound removes log₁₀ 2 ≈ 0.3 of a power of ten.
On the plane, the bracket soon becomes too narrow to see; the chart and the values below
the stage keep shrinking.

Nothing else about `f` matters, which is both the strength and the weakness. At the eighth
step `m` = 1.4140625 and `f(m)` is only −0.0004, yet the next midpoint jumps back to
1.4180, where `f` is 25 times larger. Bisection uses only the sign of `f(m)`, never its
size.

**Three roots in the bracket: it finds one** uses `x³ − 3.25x + 1.5`, whose roots are −2,
0.5 and 1.5, on `[−3, 3]`. The first midpoint is 0, where `f` is positive, so the left half
keeps the change of sign and the method closes in on −2. It finds a root, not every root.
**A midpoint lands exactly on the root** solves `x² − 0.140625`. Its root 0.375 is a sum of
powers of two, so the third midpoint is exactly the root, `f(m)` is 0 and the method stops
early.

## Cost

Each step evaluates `f` once. Starting from a bracket of width `b − a`, after `k` steps the
error bound is `(b − a) / 2^(k+1)`, so a tolerance `ε` needs about `log₂((b − a) / ε)`
steps: one correct binary digit per step, a decimal digit every 3.3 steps. The count
depends only on the width and the tolerance, never on the function, so best, average and
worst case are the same. Memory is a few numbers.

That is slow beside Newton's or the secant method, whose correct digits double or nearly
double near a root. Bisection's advantage is that it cannot fail once it has a bracket.

## Pitfalls

- **No change of sign.** **Two roots in the bracket: no change of sign** starts the same
  cubic on `[−1, 3]`. There are roots at 0.5 and 1.5 inside, but `f` is positive at both
  ends, so nothing guarantees a root and the method refuses to start. An even number of
  roots, or a root where the curve only touches the axis, hides from the sign test.
- **Discontinuities.** `1 / x` changes sign across 0 but has no root there. Bisection
  happily closes in on the jump. The guarantee needs a continuous function.
- **Testing signs with a product.** `f(a) · f(m) < 0` can underflow to 0 or overflow when
  both values are tiny or huge. Compare the signs directly, as `same_sign` does.
- **Too small a tolerance.** Below the spacing of floating-point numbers near the root, the
  midpoint equals `a` or `b` and the loop makes no progress. Cap the number of steps, as
  `max_steps` does.
- **Computing the midpoint.** `a + (b − a) / 2` stays inside `[a, b]`; `(a + b) / 2` can
  overflow for huge values.

## In practice

Bisection is the safety net inside practical root finders. Brent's method, behind
`scipy.optimize.brentq` and many library routines, keeps a bracket at all times and tries a
fast secant or interpolation step first, falling back to bisection whenever the fast step
would leave the bracket or makes too little progress. The same halving idea appears as
binary search on sorted data, and `git bisect` uses it to find the commit that introduced
a bug.
