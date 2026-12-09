## The idea

The area under a curve from `a` to `b`, the integral, has a formula only for some
functions. For the rest, measure the curve at equally spaced points and add up the area of
simple shapes that fit through them.

Cut `[a, b]` into `N` panels of width `h = (b − a) / N`. The trapezoid rule joins
neighbouring points with straight lines, so each panel is a trapezoid of area
`h · (left + right) / 2`. Simpson's rule takes the panels in pairs and fits a parabola
through the three points of each pair; the area under a parabola works out to
`h / 3 · (left + 4 · middle + right)`.

The plane shows the curve and the sample points. The trapezoids are drawn as vertical edges
joined by straight tops; Simpson's parabolas are drawn over them, one per pair of panels.
Each round doubles the panels: only the new midpoints are evaluated, and they light up as
they are added. The table records both estimates and their errors for 2, 4, 8, … panels,
and the chart plots each error as a power of ten: −4 means an error of about 0.0001.

## Why it works

A straight line through two points of a smooth curve misses it by an amount that depends on
how much the curve bends, its second derivative, and on the square of the panel width.
Over a whole interval the trapezoid rule's error is about `(b − a) · h² · f″ / 12`, so
halving `h` divides the error by 4.

A parabola follows the bend as well. Its error depends on the fourth derivative and on
`h⁴`, so halving `h` divides it by 16. Better still, a parabola fitted at three equally
spaced points integrates every cubic exactly, one degree more than it has any right to,
because the cubic's error is symmetric about the middle point and cancels.

**x⁴ from 0 to 2**, whose area is exactly 6.4, shows both rates. The trapezoid errors are
2.6, 0.66, 0.17, 0.042, 0.010: each a quarter of the last. Simpson's are 0.27, 0.017,
0.0010, 0.000065, 0.0000041: each a sixteenth. On the chart these are two straight lines,
Simpson's falling twice as steeply. **sin x from 0 to π**, area 2, behaves the same way:
32 panels leave the trapezoid rule at 1.99839 and Simpson's rule at 2.0000010.

**A cubic: Simpson's rule is exact** integrates `x³ − 3x² + 2x + 1` from 0 to 3, area 5.25.
The trapezoid estimates are 6.94, 5.67, 5.36, 5.28, closing in at the usual rate, while
Simpson's rule gives 5.25 exactly from 2 panels on. The table's Simpson error row is all
zeros.

## Cost

`N` panels need `N + 1` evaluations of `f` and `O(N)` additions. Doubling the panels
reuses every old point and evaluates only the `N` new midpoints, which is why the
evaluation count goes 3, 5, 9, 17, 33.

For a smooth function the error falls as `1 / N²` for trapezoids and `1 / N⁴` for Simpson,
so `d` correct digits cost about `10^(d/2)` evaluations with trapezoids and `10^(d/4)`
with Simpson. Simpson's rule costs the same evaluations as the trapezoid rule and is
almost always far better.

## Pitfalls

- **Too few panels to see the function.** **sin x from 0 to 3π: too few panels at first**
  has area 2, but 2 panels sample it at 0, 1.5π and 3π, where `sin` is 0, −1 and 0. The
  trapezoid rule says −4.71 and Simpson's rule −6.28, wrong in sign. The estimates only
  settle from 8 panels on, when the samples follow the wiggles. An estimate that changes
  little between two rounds may still be wrong if neither round resolved the function.
- **Rough functions.** The rates `h²` and `h⁴` assume smooth derivatives. A kink or a jump
  inside a panel, or a singularity such as `1 / √x` at 0, slows both rules to a crawl.
  Split the interval at the trouble spot.
- **An odd number of panels.** Simpson's rule needs pairs of panels.
- **Trusting the error estimate.** In practice the exact area is unknown; the difference
  between successive rounds is the usual estimate of the error. It works once the rate has
  set in, not before.
- **Rounding.** With millions of panels the sum itself accumulates rounding error.

## In practice

Adaptive quadrature routines, such as `scipy.integrate.quad` (QUADPACK) and MATLAB's
`integral`, apply higher-order relatives of these rules on each panel, estimate the error
there and split only the panels where it is large. Romberg integration combines trapezoid
estimates with successive halvings to cancel their errors one power of `h` at a time:
one round of that cancellation is exactly Simpson's rule. Trapezoids remain the method of
choice for periodic functions over a full period, where they converge faster than any
power of `h`, and for data that only exists at sampled points.
