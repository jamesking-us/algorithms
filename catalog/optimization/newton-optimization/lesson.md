## The idea

Gradient descent only knows which way is downhill. Newton's method also asks how the slope
changes: the **Hessian** `H`, the matrix of second derivatives. Together with the gradient
`g` it describes a quadratic bowl that matches the function at the current point. Newton's
method jumps straight to the bottom of that bowl. The step `d` solves the linear system
`H·d = −g`, and when the function really is a quadratic bowl, one step lands on the minimum.

The map shows the function, coloured by `log(1 + f)` so that the floor of a valley stands
out. The point labelled Newton leaves a red trail, and each of its steps is first drawn as a
yellow segment. The point labelled gradient descent leaves a blue trail; it starts at the
same place, and the two take a step each in turn. The table **Newton** holds the gradient, the two rows of the Hessian and the step,
and `Hessian` says what shape the quadratic model has: a bowl, a cap or a saddle. The chart
**slope** plots `log₁₀` of the length of the gradient for both methods: a straight line down
for gradient descent, a curve that plunges for Newton's method.

When the slope is tiny, the method stops, and the point turns green if it is a minimum, or
grey if the Hessian shows it is not.

## Why it works

Near a point `x`, a smooth function is close to its second-order Taylor model
`f(x + d) ≈ f(x) + g·d + ½·dᵀ·H·d`. The gradient of the model is `g + H·d`; setting it to zero
gives `H·d = −g`. If the true minimum is near, the model is good there, and the error after a
step is about the square of the error before it: **quadratic convergence**. The number of
correct digits doubles at every step, which is why Newton's curve in the chart drops faster
and faster.

But the bottom of the model is a minimum only if the model is a bowl: `H` **positive
definite**. At a saddle or a cap, `H·d = −g` points to the flat point of the model, which may
be a maximum or a saddle, and pure Newton's method happily converges to it. The **damped**
version repairs this in two ways. It adds a multiple of the identity to `H`, shown as
`shift`, until the model is a bowl, which bends the step towards the downhill direction. And
it halves the step, shown as `step length`, until `f` actually goes down.

## Cost

Each step evaluates the gradient and the Hessian and solves an `n`-by-`n` system: `O(n³)`
work and `O(n²)` memory in `n` dimensions. Here `n = 2` and Cramer's rule solves it.
Gradient descent is far cheaper per step, `O(n)`, but may need many more steps.

**A stretched bowl: one Newton step** is the quadratic `(x − 1)² + 4y²`. Newton's method
reaches the minimum in one step, while gradient descent creeps towards it for all 25 steps.
**A curved valley: seven steps against a crawl** is a banana-shaped valley. Newton's method
needs seven steps. For the first six the model is poor and the slope rises and falls; the
seventh takes it from about 10⁻¹ to below 10⁻⁶. After thirty
steps gradient descent is still creeping along the valley floor. **Started near a saddle:
pure Newton converges to it** starts above the saddle point of a double well, and Newton's
method goes straight to it in three steps; it turns grey. **The same start, damped: down to
the minimum** shifts the Hessian by 4 on the first step, turning the model into a bowl, and
then reaches a true minimum in six steps.

## Pitfalls

- **Saddles and maxima.** Pure Newton's method finds points where the gradient is zero, of
  any kind. Check the Hessian, or damp the step, when a minimum is wanted.
- **Far from the minimum.** The quadratic model can be poor, and the full step can overshoot
  wildly. A line search or a trust region keeps it in check.
- **Singular Hessian.** Where the function is flat in some direction, `H` has no inverse and
  the step is undefined.
- **Cost in many dimensions.** For `n` in the thousands or millions, forming and solving
  with `H` is too expensive. Quasi-Newton methods such as BFGS learn an approximation instead.
- **Do not invert `H`.** Solve the system `H·d = −g` directly, by Cholesky factorisation
  when `H` is positive definite. Inverting is slower and less accurate.

## In practice

Newton's method is the engine of many solvers: interior-point methods for linear and convex
programming, maximum-likelihood fitting in statistics (where it is called Fisher scoring or
iteratively reweighted least squares), and Gauss-Newton and Levenberg-Marquardt for least
squares, whose damping is exactly the shifted Hessian shown here. In machine learning, where
dimensions are huge, its ideas survive in quasi-Newton methods and diagonal approximations.
