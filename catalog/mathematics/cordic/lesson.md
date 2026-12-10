## The idea

Rotating the vector `(1, 0)` by an angle `θ` lands it on `(cos θ, sin θ)`. CORDIC (COordinate
Rotation DIgital Computer, Jack Volder, 1959) performs that rotation as a series of small
rotations whose arithmetic needs no multiplier: only shifts, additions and a short table.

A rotation by `α` maps `(x, y)` to `cos α · (x − y tan α, y + x tan α)`. Choose the angles
`α_i = atan(2⁻ⁱ)`, so that `tan α_i = 2⁻ⁱ`, and multiplying by it is a shift right by `i`
bits. Leave out the factor `cos α_i` for now. Step `i` is then

`x ← x − d · (y >> i)`,  `y ← y + d · (x >> i)`,  `z ← z − d · atan(2⁻ⁱ)`,

where `z` is the angle still to turn and `d = ±1` turns towards it. The table of
`atan(2⁻ⁱ)` is all the hardware stores.

On the plane, the line `target` points at the angle `θ` and the circle has radius 1. The vector
`(x, y)` swings back and forth around the ray, each swing smaller, while the numbered
points trail behind it. The table `steps` lists each step's angle, direction `d`, the new
`x` and `y`, and the angle left, which the chart plots as it shrinks towards 0.

## Why it works

The angles shrink by roughly half at each step: 45°, 26.57°, 14.04°, 7.13°, 3.58°, … Each is
smaller than the sum of all that follow it, so whatever is left after a step, on either
side, can still be reached by the steps that remain. After `n` steps the angle left is at
most about `atan(2^−(n−1))`, roughly `2^−(n−1)` radians: one more bit of accuracy per step. In **30°, sixteen steps** the angle left goes
30, −15.0, 11.57, −2.47, 4.65, 1.08, −0.71, … and ends at 0.0000.

Leaving out the factor `cos α_i` stretches the vector by `1/cos α_i = √(1 + 2⁻²ⁱ)` at every
step, whichever way it turns. So the total stretch is the same for every angle:
`1/K = √2 · √1.25 · √1.0625 · … ≈ 1.6468`. Watch the vector leave the unit circle in **30°,
sixteen steps**: it ends 1.6468 long, and one multiplication by `K ≈ 0.60725` brings it back,
giving cos 30° ≈ 0.86601 and sin 30° ≈ 0.50002.

All numbers here are fixed point, as in hardware: whole numbers in units of `2⁻¹⁶`, so a
shift right really is division by a power of two.

## Cost

Each step is two shifts, three additions and a table lookup, and each step adds about one bit.
`b` bits of accuracy take about `b` steps and a table of `b` angles, with no multiplier
at all if the gain is folded in. In **75°, starting from (K, 0) as hardware does** the vector
starts `K` long, inside the circle, and the steps' stretch brings it out to length 1 by
itself: the last step is the answer, and there is no final multiplication.

## Pitfalls

- **The range is limited.** The angles add up to about 99.88°, so a larger angle cannot be
  reached. **150°: a quarter turn first** turns by 90° before the steps start, which only
  swaps `x` and `y` and changes a sign, and leaves 60° for the steps.
- **Too few steps.** **−50°, only eight steps** stops with 0.04° still to turn, so cos and
  sin are only good to about three decimal places (0.6433 instead of 0.6428). Each extra
  step halves the error.
- **Fixed-point precision.** The numbers have only 16 bits after the point, so even with
  enough steps the last bits are rounding noise: the results above are off by about 10⁻⁵.
  Hardware adds guard bits.
- **Forgetting the gain.** Without the correction by `K` the results are 1.6468 times too
  large. `K` depends on the number of steps, but settles to six digits after a dozen.

## In practice

CORDIC computed the trigonometric functions of the HP-35 and later pocket calculators and of
the Intel 8087 maths coprocessor. It is still used wherever multipliers are expensive or
absent: FPGAs, microcontrollers, digital radio mixers and motor controllers. Run in
"vectoring" mode, turning `(x, y)` until `y` is 0, the same loop computes `atan2` and the
length of a vector; hyperbolic and linear variants give `exp`, `log`, square roots,
multiplication and division. General-purpose CPUs now have fast multipliers and use
polynomial approximations instead.
