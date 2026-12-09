## The idea

A differential equation `y′ = f(t, y)` gives the slope of the unknown curve `y(t)` at every
point. Starting from a known value `y(t₀) = y₀`, a numerical solver follows the curve in
steps of size `h`.

Euler's method uses the slope at the start of each step and moves along it in a straight
line: `y_next = y + h · f(t, y)`. The classical Runge-Kutta method, RK4, measures the slope
four times inside the step: `k1` at the start, `k2` at the middle using a half step along
`k1`, `k3` at the middle again using a half step along `k2`, and `k4` at the end using a full
step along `k3`. It then moves along the weighted average `(k1 + 2k2 + 2k3 + k4) / 6`.

The plane shows the exact solution as a thin curve. The Euler path is grey and the RK4 path
orange, both extended one step at a time. During each RK4 step the four slopes appear as
short lines at the points where they were measured. The chart plots each method's error as
a power of ten against `t`: −3 means the computed value is off by about 0.001.

## Why it works

Over one step, the true curve bends, so a straight line along the starting slope misses it
by an amount proportional to `h²`. Over the `1 / h` steps needed to cover a fixed interval
these errors add up to something proportional to `h`: Euler's method is first order.

RK4's four slopes sample the bending across the whole step. The weights 1, 2, 2, 1 are
Simpson's rule's 1, 4, 1 with the middle weight shared by `k2` and `k3`, and together with
the points where the slopes are measured they make the step agree with the Taylor series
of the true solution up to the `h⁴` term. Its error per step is proportional to `h⁵`, and
the total error to `h⁴`: halving `h` divides it by about 16.

**y′ = y with step 0.5** follows `eᵗ` from 1 to `t = 2`, where the exact value is 7.389.
Each Euler step multiplies by 1.5, so it reaches 1.5⁴ = 5.06. Each RK4 step multiplies by
`1 + h + h²/2 + h³/6 + h⁴/24` = 1.6484, the Taylor series of `e^0.5` = 1.6487 cut off
after the `h⁴` term, and reaches 7.38397, off by 0.005. **y′ = y with step 0.25** halves
the step: Euler improves only to 5.96, off by 1.43, while RK4 reaches 7.388665, off by
0.0004, thirteen times better. The ratio approaches 16 as `h` shrinks.

**Logistic growth y′ = 2y(1 − y)** starts at 0.05 and rises to 1 along an S-shaped curve.
Euler lags behind on the way up, by 0.18 at `t = 1.5`, then overshoots: at `t = 4` it says
0.999998 where the true value is 0.9937. RK4 stays within 0.0014 throughout, close enough
that its path covers the exact curve.

## Cost

Euler's method evaluates `f` once per step and RK4 four times, so for the same step size
RK4 costs four times as much. But for the same accuracy it needs far fewer steps. On the
growth example with `h = 0.25`, Euler makes 8 evaluations for an error of 1.43; RK4 with
`h = 0.5` makes 16 for an error of 0.005. To gain one more digit, Euler needs ten times as
many steps and RK4 only about 1.8 times as many.

Memory is constant: each step needs only the current value and the four slopes.

## Pitfalls

- **Instability.** **Fast decay y′ = −10y with too large a step** has the solution
  `e^(−10t)`, which falls to 0.08 after one step of 0.25. Euler's step multiplies by
  `1 − 10 · 0.25 = −1.5`, so its path alternates in sign and grows: −1.5, 2.25, −3.4, …,
  25.6 at `t = 2`, while the true value is 2 · 10⁻⁹. RK4 multiplies by 0.648 per step, so it
  decays, but far too slowly: 0.031 at `t = 2`. Euler is stable for this equation only
  when `h < 0.2`, RK4 when `h < 0.279`. Equations with such fast-decaying parts are called
  stiff, and they need implicit methods, not smaller and smaller explicit steps.
- **Trusting a single run.** Without the exact solution, the error is unknown. Run again
  with half the step and compare, or use an embedded method that estimates it.
- **A fixed step.** A step small enough for the fastest part of the solution wastes effort
  where it is smooth. Adaptive solvers change `h` as they go.
- **Rough right-hand sides.** The `h⁴` rate assumes `f` is smooth. Jumps in `f`, such as a
  switch turning on, should fall on step boundaries.
- **Long runs.** For orbits and other conserved systems, RK4 slowly drifts in energy.
  Symplectic methods such as velocity Verlet keep it bounded.

## In practice

The workhorse solvers are adaptive Runge-Kutta pairs: `ode45` in MATLAB and the default
`RK45` in `scipy.integrate.solve_ivp` use the Dormand-Prince pair, which computes a fourth-
and a fifth-order step from the same six or seven slopes and uses their difference to
choose the next step size. Stiff problems, common in chemical kinetics and circuit
simulation, go to implicit methods such as backward differentiation formulas (`ode15s`,
`BDF`, CVODE). Plain RK4 with a fixed step remains popular in games, physics demonstrations
and real-time control, where the step is set by the frame rate anyway.
