## The idea

The problem is to find an `x` where `f(x) = 0`: a root. Few equations can be solved by
rearranging them. Newton's method starts from a guess and improves it.

Close to any point, a smooth curve is nearly the same as its tangent line. Finding where a
straight line crosses zero is easy. So draw the tangent at the current estimate, follow it
to the axis, and take that crossing as the next estimate:
`next x = x − f(x) / f′(x)`, where `f′(x)` is the slope of the curve at `x`.

The plane shows the curve and the horizontal axis where `f(x)` is 0. Each estimate is a
point on the curve, labelled `x0`, `x1` and so on. The highlighted line is the tangent at
the newest point, drawn down to the axis. The next point appears on the curve directly
above or below that crossing. The chart on the right plots the estimate against the step,
and `x` and `f(x)` are listed below the stage.

Two functions are used. The first is `x² − 2`, whose positive root is the square root of 2,
1.41421356…. The second is the cubic `x³ − 2x + 2`, which has one root, near −1.7693.

## Why it works

The tangent at the point `(x, f(x))` has slope `f′(x)`. Going along it from height `f(x)`
down to height 0 takes a horizontal step of `−f(x) / f′(x)`. That is the whole formula.

Near a root the tangent and the curve part only slowly, and the error of the next estimate
is proportional to the square of the current error. In practice the count of correct
digits doubles at every step. **The square root of 2, from a good start** shows it:
2, 1.5, 1.41667, 1.4142157, 1.41421356237469, and then every digit a 64-bit number can
hold. `f(x)` falls as 0.25, 0.007, 0.000006, 0.0000000000045.

The doubling begins only once the estimate is close. **The square root of 2, from far
away** starts at 12. For this function the formula simplifies to the average of `x` and
`2 / x`, and when `x` is large that is about half of `x`: 12, 6.08, 3.21, 1.91. Only then
does the fast phase take over. This curve bends upwards everywhere, so each tangent lies
below it and every estimate after the start lands on the right of the root. The estimates
can only move towards it.

Without such a shape nothing is promised. In **A cubic, from a start that wanders** the
estimates go 0.5, 1.4, 0.90, −1.29, −2.11 before they settle. Near 0.90 the curve is
almost level, so the tangent travels a long way before it meets the axis. In
**The same cubic from 0: caught in a loop** the tangent at 0 leads to 1 and the tangent at
1 leads back to 0. The chart is a zigzag, and the run gives up after eight steps.

## Cost

Each step evaluates the function and its slope once. For a polynomial, Horner's rule does
each with one multiplication and one addition per coefficient.

Close to a root, the doubling of correct digits means that about `log₂ d` steps give `d`
digits. The good start needs five steps for sixteen digits. Far from the root there is a
slower phase first: the start at 12 takes seven steps, three of them spent halving.

In general there is no bound at all, because the method may never arrive.

## Pitfalls

- **Assuming it converges.** Loops, wandering and escape to infinity are all possible.
  Always limit the number of steps, as `max_steps` does here, and report the failure.
- **A flat tangent.** Where the slope is 0 the tangent never meets the axis and the
  formula divides by zero. The code stops there. A slope that is merely small is nearly as
  bad: it throws the next estimate far away.
- **Repeated roots.** Where the curve only touches the axis, as `x²` does at 0, the
  doubling is lost and each step merely halves the error.
- **Which root.** A function with several roots gives whichever one the start leads to,
  and that is not always the nearest.
- **The stopping test.** This code stops when `f(x)` is within `tolerance` of zero. A
  tolerance below the rounding error of `f` is never met. On a very flat curve a small
  `f(x)` does not mean that `x` is close to the root.
- **No derivative.** If the slope cannot be computed, the secant method estimates it from
  the last two points and converges nearly as fast.

## In practice

Newton's method is how square roots and reciprocals are computed inside processors and
big-number libraries, where the doubling of digits is worth a great deal. With many
variables, the slope becomes a matrix of partial derivatives, and the same step solves the
systems of nonlinear equations behind circuit simulators and physics engines. Applied to
the derivative of a function it finds minima, which makes it a method of optimization.

Library root finders such as Brent's method combine a fast step with bisection, which
cannot fail once the root is known to lie between two points.
