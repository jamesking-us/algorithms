## The idea

Solving `A·x = b` for a **symmetric positive definite** matrix `A` is the same as finding the
bottom of the bowl

`f(x) = ½·xᵀAx − bᵀx`

because the slope of that bowl is `A·x − b`, which is zero exactly at the solution. The
**residual** `r = b − A·x` therefore points straight downhill.

**Steepest descent** walks along the residual, as far as the bowl keeps going down, and
repeats. On a stretched bowl it zig-zags: each step ends where the walk is tangent to a
contour line, so the next direction is at right angles to the last, and progress across the
long axis is slow.

The **conjugate gradient** method changes one thing. The next direction is the new residual
plus a multiple `β` of the previous direction:

```
α = (rᵀr) / (pᵀAp)          x ← x + α·p          r ← r − α·A·p
β = (r_newᵀ r_new) / (rᵀr)   p ← r_new + β·p
```

On screen both methods start from the same point over the contour field; the purple diamond
is the exact solution. The yellow line is conjugate gradient's current search direction, its
trail is light blue, and the steepest-descent trail is orange. The table holds conjugate
gradient's `x`, `r` and `p`. The chart plots the squared length of each method's residual.

## Why it works

The choice of `β` makes the new direction **conjugate** to the old one: `p_newᵀ·A·p_old = 0`.
That means a step along the new direction does not spoil the minimisation already done along
the old one. Each step finishes off one direction for good, so in `n` dimensions the method
reaches the exact bottom after at most `n` steps (in exact arithmetic). In two dimensions,
that is two steps.

**A stretched bowl: two steps against a zig-zag** uses `A = [[3, 1], [1, 1]]`, whose bowl is
about six times as steep one way as the other. Both methods take the same first step, along
the residual, so their curves agree at step 1. Then steepest descent turns at right angles
and begins to zig-zag; it takes 23 steps to bring the residual below the tolerance.
Conjugate gradient bends its second direction by `β = 0.59` and lands on the solution at step
2. The table then shows a residual of about 10⁻¹⁶, which is rounding, not error in the method.

**A round bowl: one step for both** uses `A = 2·I`. Every contour is a circle, so the
residual points straight at the solution and both methods arrive in one step, with `α = 0.5`.

**Starting on an axis of the bowl: one step for both** uses a stretched bowl,
`A = [[3, 1], [1, 3]]`, but starts on one of its axes. There the residual again points straight
at the solution, and one step is enough for both methods. Steepest descent's zig-zag
depends on the start as well as the shape.

## Cost

| Measure | Cost |
|---|---|
| One step | one product `A·p`, plus a few dot products |
| Steps, exact arithmetic | at most n |
| Steps in practice | about √κ · log(1/ε), where κ is the ratio of largest to smallest eigenvalue |
| Memory | O(n): four vectors |

Steepest descent needs about κ · log(1/ε) steps, so the gap grows with how stretched the bowl
is. Conjugate gradient never needs `A` itself, only a way to multiply by it, which is what
makes it suitable for huge sparse matrices.

## Pitfalls

- **Not symmetric or not positive definite.** The method relies on `f` being a bowl. For
  other matrices use GMRES, BiCGSTAB or conjugate gradient on the normal equations.
- **Rounding.** In floating point the directions slowly lose conjugacy, and the n-step
  promise becomes an approximate one. In practice the method is run as an iteration until the
  residual is small.
- **Ill-conditioning.** With κ in the millions convergence is slow. A **preconditioner**,
  an easy-to-invert approximation `M` of `A`, solves `M⁻¹A·x = M⁻¹b` instead and is almost
  always used.
- **Updating `r` recursively.** `r ← r − α·A·p` saves a product but drifts from the true
  residual; long runs sometimes recompute `b − A·x`.

## In practice

Preconditioned conjugate gradient is the workhorse for the large sparse symmetric systems
that come from finite-element and finite-difference simulations, structural analysis, and
image reconstruction. Nonlinear conjugate gradient (Fletcher-Reeves, Polak-Ribière) uses the
same direction update with a line search to minimise general smooth functions, and Krylov
methods such as Lanczos and GMRES grow out of the same ideas.
