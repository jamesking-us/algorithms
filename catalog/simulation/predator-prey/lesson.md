## The idea

Alfred Lotka (1925) and Vito Volterra (1926) wrote down the simplest model of predators
and their prey. With `x` prey (rabbits, say) and `y` predators (foxes):

`x' = α·x − β·x·y`   prey breed at rate `α` and are eaten when they meet a predator
`y' = δ·x·y − γ·y`   predators grow by eating and die off at rate `γ`

Every input here uses `α = 1`, `β = 0.1`, `γ = 1.5`, `δ = 0.075`. The equations have no
formula for their solution, so they are stepped forward in time with the classical
fourth-order Runge–Kutta method (RK4), `h` time units per step.

There are two views. The chart shows both populations over time. The **phase plane** has
prey across and predators up; the point "now" is the current state, and the vermillion
"RK4 orbit" is the trail it leaves. The diamond marks the **equilibrium**
`(γ/δ, α/β) = (20, 10)`, where both populations would stay put.

**Boom and bust: two full cycles** starts with 10 prey and 5 predators. Prey multiply
almost unchecked to 40; the predators, well fed, climb to 23 and eat the prey down to 8;
the starving predators fall to 3, and the cycle starts again. The orbit is a closed loop
round the equilibrium, travelled twice. **Near the equilibrium: a small, almost
elliptical orbit** starts at 24 prey and 10 predators: the swings are small and the loop
is nearly an ellipse. **Far from it: predators almost die out** starts with 50 prey and
2 predators: the prey boom to 66, the predators to 41, and then the predators crash to
0.7, a huge, lopsided loop. **Euler's method beside RK4: an orbit that spirals out**
adds a second, pink "Euler orbit" from the same start with the same step, using Euler's
method, which takes the slope once per step. The variables show `V` for both (below):
RK4's stays at −3.813 to four digits, Euler's climbs to −0.10, and its orbit spirals
outwards round the RK4 loop.

## Why it works

Divide the two equations and the time drops out; separating the variables and
integrating shows that

`V = δ·x − γ·ln x + β·y − α·ln y`

never changes along a solution. `V` is lowest at the equilibrium and rises in every
direction, like a bowl; the solutions run round the bowl at a fixed height, which is why
every orbit is closed and the populations cycle for ever, with neither dying out nor
settling. Near the bottom the bowl is nearly a paraboloid, so the orbits are nearly
ellipses and the period is close to `2π/√(αγ) ≈ 5.1` time units; bigger orbits are
slower.

RK4 combines four slopes per step so that its error per step is `O(h⁵)`; with `h = 0.2`
it follows the closed orbit closely. Euler's method follows the tangent: on a curve that
bends towards the inside, the tangent always points slightly outside, so every step
gains a little `V`, and the orbit is not closed but a spiral.

## Cost

Each step costs a constant amount of work: four evaluations of the slope for RK4, one
for Euler. Covering a time `T` takes `T/h` steps. The error of RK4 over a fixed time
falls as `h⁴`, Euler's only as `h`, so for the same accuracy RK4 needs far fewer steps,
which more than pays for its four evaluations. Adaptive methods (RK45) change `h` as they
go: small steps where the orbit turns fast near the axes, large ones elsewhere.

## Pitfalls

- **Euler's method for oscillations.** It always spirals outwards here, whatever `h`; a
  smaller step only slows the drift. Long runs need a better integrator, or one that
  keeps `V` exactly (symplectic methods for systems with such a quantity).
- **Near-zero populations.** In the third input the predators fall to 0.7. The equations
  let them recover from any positive amount; a real population of 0.7 foxes is extinct.
  Models with whole animals and chance (stochastic models) can die out.
- **Steps too large for fast phases.** Near the axes the populations change by a factor
  of `e` in under a time unit; a step of 1 would overshoot and can go negative.
- **Logarithms of zero.** `V` is only defined for positive populations.

## In practice

Hudson's Bay Company records of lynx and snowshoe hare pelts show cycles of about ten
years that look like these orbits, and the model is the starting point of mathematical
ecology. Its flaw, that any starting point keeps its own orbit for ever, is fixed by
adding prey crowding (logistic growth) and predator satiation, giving damped cycles or a
stable limit cycle. The same equations describe chemical oscillators, competing firms
and the interplay of immune cells and pathogens.
