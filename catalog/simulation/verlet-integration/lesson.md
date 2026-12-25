## The idea

A simulation moves its particles forward in small time steps `dt`. The obvious way to do
that is **forward Euler**: keep each particle's position `x` and velocity `v`, then move
with the old velocity and update the velocity from the old acceleration `a`:

`x ← x + v·dt`, `v ← v + a·dt`

**Verlet integration** (Loup Verlet, 1967, after Størmer's use of the same formula for
charged particles in 1907) stores no velocity at all. It keeps the current position and
the previous one, and steps with

`x_next = 2·x − x_prev + a·dt²`

The velocity is still there implicitly: `x − x_prev` is the last move, and the particle
repeats it plus the acceleration's contribution. When a velocity is needed (for the
kinetic energy) it is read off the positions, for example `(x_next − x_prev) / (2·dt)`.

**A spring orbit: forward Euler spirals out, Verlet stays round** pulls a particle
towards the anchor with the force `a = −x` and starts it sideways, so the exact path is a
circle of radius 1. With `dt = 0.2`, Euler (orange) spirals outwards on every lap. After
45 steps its energy is 5.84 times what it started with. Verlet (sky blue) stays on its
circle, and its energy line in the chart stays at 1.0.

**A chain of springs pinned at both ends: energy holds steady** hangs five free particles
between two pinned ones (pink) on springs. It is released straight and falls under
gravity. Then it swings up and down between the straight line and a sag about 2.25 below
the pins. Kinetic and potential energy trade places in the chart, while their total
stays flat at about 12.02.

**A falling rope: fixed-length links by relaxation** replaces springs by links that must
keep length 1. After each Verlet step, every link is pulled back towards its length four
times in turn. This is Thomas Jakobsen's relaxation from the game *Hitman: Codename 47* (2000). The
rope is released level from its pinned left end and swings down. The worst link is never
more than about 8% off in `(d² − L²) / L²`, so about 4% in length.

## Why it works

Write the Taylor series of the position one step forward and one step back:

`x(t ± dt) = x ± v·dt + a·dt²/2 ± (jerk)·dt³/6 + …`

Adding the two cancels every odd term, and the result is the Verlet formula with an error
of order `dt⁴` per step. Forward Euler keeps only the first two terms. Its error is
`dt²` per step, and on the oscillator it has a direction: each step multiplies the
energy by exactly `1 + dt²`. Here that is 1.04, and `1.04⁴⁵ ≈ 5.84`, exactly the value in the chart.

Error per step is not the whole story. Verlet is **time-reversible**: swap `x_next` and
`x_prev` and the same formula runs the motion backwards. It is also **symplectic**,
which means it preserves the area of regions in position–velocity space. Such methods do
not conserve the energy exactly. Instead they conserve a nearby "shadow" energy, so the
true energy wobbles around a fixed value and does not drift, even over millions of steps.
That is why the chain's total stays flat while Euler's grows without limit.

Constraints fit Verlet because the velocity is implicit. If a particle is moved to fix a
link, its next step automatically includes that correction, and no velocity has to be
adjusted to match. Jakobsen's correction avoids a square root. It moves each end by
`(L² / (d² + L²) − ½)` times the link's offset, which is close to the exact
`(L − d) / (2d)` when `d` is near `L`. Repeating the passes makes all the links agree
better.

Relaxation removes energy. Projecting particles back onto their links throws away
the velocity along each link, as in an inelastic collision. The rope's total energy
drops from −0.18 to −15.4, mostly in two jerks, around steps 35–40 and 115–120, when the
swinging rope snaps taut. For cloth and ragdolls in games this damping is welcome,
because it keeps them stable.

## Cost

A step computes each particle's acceleration once, which is `O(n)` for springs between
neighbours. Forward Euler also computes it once per step. Verlet keeps two positions per
particle instead of a position and a velocity, so the memory is the same, `O(n)`. Each
relaxation pass goes over every constraint once, so `k` passes cost `O(n · k)`. More
passes make stiffer links. Fewer passes make the rope stretchy.

## Pitfalls

- **The first step.** Verlet needs a previous position. Set it to `x − v·dt` (or, more
  accurately, `x − v·dt + a·dt²/2`), or start at rest with `x_prev = x` as the chain and
  rope do.
- **Changing `dt`.** The formula assumes that the last step took the same time as the
  next one. A variable time step needs the corrected form
  `x + (x − x_prev)·(dt/dt_prev) + a·dt²`, or a switch to velocity Verlet.
- **Velocity-dependent forces.** Drag or magnetism needs `v` at the current time, which
  plain position Verlet only knows one step late. **Velocity Verlet** (the same
  trajectory, with `v` stored and updated in two half steps) is the usual answer.
- **Energy is not exactly conserved.** It oscillates around the true value, and the
  wobble shrinks as `dt²`. Too large a step still blows up: for a spring of frequency
  `ω`, Verlet is stable only while `ω·dt < 2`.
- **Pinned particles.** Skip them in the step and in the corrections. Otherwise a pinned
  end creeps. In the rope, the first link gives its whole correction to the free end.

## In practice

Velocity Verlet, or the equivalent leapfrog scheme, is the standard integrator of
molecular dynamics (GROMACS, LAMMPS, NAMD). It is also used in planetary and galaxy
simulations, where orbits must stay closed over billions of steps. Position Verlet with
constraint relaxation, after Jakobsen, became a common way to simulate cloth, rope,
ragdolls and soft bodies in games. Its successor, position-based dynamics, is in PhysX
and many engines. Forward Euler survives where the forces damp everything anyway, or
where accuracy does not matter. When energy has to stay put, a symplectic method like
Verlet is the default choice.
