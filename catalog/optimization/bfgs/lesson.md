## The idea

Newton's method converges fast because it knows the curvature of the function: it solves
`H·d = −g` with the Hessian `H` of second derivatives. Often those derivatives are not
available, or are too expensive to compute. **BFGS**, named after Broyden, Fletcher,
Goldfarb and Shanno, learns the curvature instead, from the steps it takes.

It keeps a matrix `H` that stands in for the **inverse** of the Hessian, starting from the
identity. Each iteration has three parts:

1. Step along `p = −H·g`. With `H` the identity this is plain steepest descent.
2. Choose the step length by a backtracking line search: start at 1 and halve until `f`
   drops by a reasonable share of what the slope promises.
3. Correct `H` with what the step taught. The step was `s`; the gradient changed by `y`.
   The new `H` is the closest one to the old that maps `y` back to `s`: `H·y = s`.

The map shows the function, coloured by `log(1 + f)`, with the minimum as a violet diamond.
The point labelled BFGS leaves a red trail. The point labelled steepest descent runs the same
line search along plain −g and leaves a blue trail; the two take a step each in turn. Each method's point turns green when its gradient is tiny. The
table **BFGS** shows the two rows of `H`, the last step `s` and the change in gradient `y`.
The chart **slope** plots `log₁₀` of the length of the gradient for both methods.

## Why it works

A quadratic function has a constant Hessian, and its gradient changes linearly: `y = Hess·s`
for every step. So `H·y = s` is exactly what the true inverse Hessian does to the step just
taken. That is the **secant equation**, and it says the new `H` agrees with the curvature
along the direction just explored.

One equation does not determine a whole matrix. BFGS changes `H` as little as possible,
in a particular sense, keeping it symmetric. If `H` is positive definite and `yᵀs > 0`, the
new `H` is positive definite too, so `−H·g` always points downhill. When `yᵀs` is not
positive the update is skipped, with a note.

After a few steps in different directions `H` has learned the curvature where it matters. On
a quadratic in `n` dimensions with exact line searches, BFGS reaches the minimum in at most
`n` steps, and on smooth functions it converges **superlinearly**: faster than any fixed
ratio per step, though not quite as fast as Newton.

## Cost

Each iteration costs a gradient, a few function values for the line search, and `O(n²)`
work for the matrix: no second derivatives, and no linear system to solve. The memory is the
`n`-by-`n` matrix `H`.

**Rosenbrock's banana: BFGS against steepest descent** is the classic test: a narrow valley
curving round to the minimum at (1, 1). Steepest descent bounces between the valley walls and
after 36 steps its slope is still above 10. BFGS learns the valley's shape, follows its
floor, and stops after 34 steps with the slope below 10⁻⁷. **A stretched bowl: H learns the
shape** is a quadratic ten times steeper in `y` than in `x`. After a few steps `H` holds the
inverse curvature, and BFGS is done in six. Steepest descent is still going after thirty.
**A shallower banana from above** bends the valley less: BFGS finishes in 21 steps, while
steepest descent is still at a slope of about 0.4 after thirty.

## Pitfalls

- **The line search matters.** BFGS needs `yᵀs > 0` to keep `H` positive definite. A line
  search meeting the Wolfe conditions guarantees it; plain backtracking, as here, usually
  does, and the update is skipped when it does not.
- **The first steps are slow.** Until `H` has learned something, BFGS is steepest descent.
  Scaling the initial `H` by `sᵀy / yᵀy` after the first step helps.
- **Memory in high dimensions.** For a million parameters, `H` has a trillion entries.
  **L-BFGS** keeps only the last few `s` and `y` pairs and applies `H` from them.
- **Noisy gradients.** The secant equation trusts `y`. With stochastic gradients, as in deep
  learning, `y` is mostly noise and BFGS goes wrong.
- **Non-smooth functions.** Where the gradient jumps, `y` says nothing about curvature.

## In practice

BFGS and L-BFGS are the default unconstrained optimizers in most scientific software:
`scipy.optimize.minimize` uses BFGS by default, and L-BFGS fits logistic regression,
conditional random fields and many other smooth models with up to millions of parameters.
They need only the function and its gradient, which automatic differentiation provides.
