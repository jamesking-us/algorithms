## The idea

Minimising `f(x, y)` is easy to state: walk downhill. Minimising it **subject to a
constraint** `g(x, y) = 0` is different: the point must stay on a curve, and the lowest point
on the curve is usually not where the gradient of `f` vanishes.

Picture the contour lines of `f`. Walking along the constraint curve, `f` goes down as long
as the curve crosses contour lines towards lower values. It stops going down where the curve
**touches** a contour line without crossing it. There the two curves are tangent, so their
normals are parallel: `∇f = λ·∇g` for some number `λ`, the **Lagrange multiplier**. With
`g = 0` that gives three equations for three unknowns, `x`, `y` and `λ`. They say that the
**Lagrangian** `L = f − λ·g` is flat in all three directions.

The map shows `f` with its minimum as a violet diamond, and the constraint `g = 0` in light
blue. The point labelled x is the current guess, with its red trail. Through it, the yellow curve is the contour line of
`f`; the orange arrow is `∇f` and the pink arrow is `λ·∇g`. At the answer the yellow curve
touches the blue one and the two arrows coincide. `∇f × ∇g` is zero exactly when the
gradients are parallel. The table shows `x`, `y`, `λ` and the three parts of `∇L`, and the
chart **residual** plots `log₁₀` of the length of `∇L`. The three equations are solved by
Newton's method: each step solves a 3-by-3 linear system for the change in `x`, `y` and `λ`.

## Why it works

At a constrained minimum, moving along the curve cannot lower `f` to first order, so `∇f`
has no component along the curve: it is perpendicular to it, like `∇g`. Two vectors that are
both perpendicular to the same curve are parallel, which is `∇f = λ·∇g`. The multiplier
measures how much the best value of `f` would change if the constraint were relaxed to
`g = ε`: its sensitivity, or shadow price.

The equations hold at every point where a contour line touches the curve, which includes
maxima along the curve. So the method checks the **second-order** condition: does `f` curve
up along the constraint? The point turns green if it does, grey if it does not.

Newton's method on the three equations converges quadratically near a solution, just as for
unconstrained problems: the residual's digits double with each step.

## Cost

Each step evaluates both gradients and second derivatives and solves a linear system of size
`n + m` for `n` variables and `m` constraints: here 3. Near the answer, a handful of steps
reach machine precision.

**A line constraint: one Newton step** minimises a quadratic on a straight line. The
equations are then linear, and one step solves them exactly. **A circle constraint:
quadratic convergence** starts on the unit circle. The first step overshoots to the edge of
the map, and the next six home in on the point of the circle nearest the bowl's centre, the
error squaring each time. **Stretched contour lines touching a circle** weights the `y` part
of `f` four times as much. Its contour lines are ellipses, and the answer is not the point of the circle
nearest the centre in plain distance but where an ellipse touches the circle. **A start on the
far side finds a maximum** starts opposite the answer. The equations are just as satisfied
on the far side of the circle, at the point where `f` is largest, and Newton's method finds
that point in three steps. The second-order check marks it grey.

## Pitfalls

- **Stationary is not minimal.** The Lagrange conditions also hold at constrained maxima and
  saddles, as **A start on the far side** shows. Check the second-order condition.
- **Newton needs a good start.** Far from the answer, the step can leave the region of
  interest, or the linear system can be singular. A line search on a merit function, or an
  augmented Lagrangian, makes the method robust.
- **The starting multiplier.** A poor `λ` gives a poor first step even from a good point. A
  least-squares guess, `λ = (∇f·∇g)/(∇g·∇g)`, is used here.
- **Degenerate constraints.** Where `∇g = 0`, the condition `∇f = λ·∇g` cannot hold, and the
  method can fail even at the true minimum.
- **Inequalities.** A constraint `g ≤ 0` adds the Karush-Kuhn-Tucker conditions: the
  multiplier must have the right sign, and is zero when the constraint is not active.

## In practice

Lagrange multipliers are the language of constrained optimisation. Sequential quadratic
programming, the workhorse for smooth nonlinear problems, runs Newton's method on exactly
these equations with safeguards. In economics the multiplier is the marginal value of a
budget; in mechanics it is the force that holds a body on its track; and in machine learning
it gives the dual problem of the support vector machine.
