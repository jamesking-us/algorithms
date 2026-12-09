## The idea

Wilhelm Lenz proposed, and his student Ernst Ising solved in one dimension (1925), a
model of a magnet so simple it fits on a grid. Each cell holds a **spin**: up (yellow,
`+1`) or down (blue, `-1`). Neighbouring spins that agree lower the energy, those that
disagree raise it:

`E = −(sum of sᵢ · sⱼ over all pairs of neighbours)`

The lattice wraps round, so a spin on the right edge is a neighbour of the one on the left
edge, and every spin has four neighbours. At temperature `T` the magnet does not simply
sit in its lowest-energy state; heat keeps flipping spins. The **Metropolis algorithm**
(1953) simulates this one spin at a time:

1. Pick a random spin (orange) and work out the energy change of flipping it:
   `ΔE = 2 · s · (sum of its four neighbours)`, one of −8, −4, 0, 4 or 8.
2. If `ΔE ≤ 0`, flip it. Otherwise flip it with probability `exp(−ΔE / T)`.

A **sweep** is as many attempts as there are spins. The chart shows the energy and the
**magnetisation** (the sum of the spins) per spin after every sweep.

**Cold (T = 1.5): order from a random start** shows 30 attempts one by one, then a sweep
at a time. Patches of agreeing spins grow, merge and take over: after 12 sweeps every spin
points up and the energy per spin is −2, the lowest possible. **Cold again, another
start: domains that linger** ends with a band of up spins that wraps round the lattice:
its two straight edges cost energy, but shrinking it means first flipping spins that have
two or three agreeing neighbours, which is unlikely in the cold, so it stays.
**Hot (T = 4): an ordered magnet melts** starts with every spin up; within 6 sweeps the
magnetisation falls to about 0 and the lattice is a random mess. **Near the critical
temperature (T = 2.27): big swings** shows the in-between: large regions form and
dissolve, and the magnetisation wanders from +0.38 to −0.84 in six sweeps.

## Why it works

A system in equilibrium at temperature `T` is found in a state of energy `E` with
probability proportional to `exp(−E / T)` (the Boltzmann distribution). The Metropolis
rule satisfies *detailed balance*: the chance of moving from state `a` to state `b`,
times the probability of `a`, equals the reverse, because the acceptance probabilities
differ by exactly the ratio `exp(−(E_b − E_a) / T)`. So once the chain has run long
enough, it visits states as often as the Boltzmann distribution says, without that
distribution ever being computed: its normalising constant sums over all `2ⁿ` states.

Low `T` punishes every uphill flip, and the lattice slides down to an ordered state; high
`T` accepts almost everything, and entropy wins. In two dimensions Lars Onsager showed
(1944) that the switch is sharp: below `T_c = 2 / ln(1 + √2) ≈ 2.269` an infinite lattice
is magnetised, above it not. Near `T_c` domains of every size appear, which is why the
third input swings so wildly.

## Cost

An attempt looks at one spin and its four neighbours: `O(1)`. A sweep of `n` spins is
`O(n)`, and so is the space. The catch is how many sweeps are needed: near `T_c`
successive states are strongly correlated ("critical slowing down"), and the number of
sweeps needed grows with the lattice size. Cluster algorithms (Swendsen–Wang, Wolff)
flip whole domains at once and avoid most of it. The exponential costs nothing extra in
practice: `ΔE` takes only two positive values, so `exp(−4/T)` and `exp(−8/T)` can be
computed once.

## Pitfalls

- **Equilibration.** The first sweeps remember the start; measure only after the
  energy has settled, and average over many sweeps after that.
- **Finite size.** A 10 × 10 lattice has no sharp transition, and its magnetisation can
  flip sign as a whole; the domains input shows how long a small system can be stuck.
- **Periodic edges.** Without wrapping, edge spins have fewer neighbours and the results
  change; with wrapping, a lattice of side 2 meets the same neighbour on both sides, and
  side 1 makes a spin its own neighbour, which breaks the energy change formula.
- **Random site, not sweep order.** Updating spins in a fixed order is also valid, but
  updating all spins at once from the old state is not: neighbours flip together and the
  lattice oscillates.

## In practice

The Ising model is the standard example of a phase transition and the testing ground for
Monte Carlo methods. Its relatives describe alloys (which atom sits on which site),
lattice gases, neural networks (Hopfield networks and Boltzmann machines have exactly this
energy) and image denoising, where each pixel prefers to agree with its neighbours.
Metropolis sampling, invented for this kind of physics, became the basis of Markov chain
Monte Carlo in statistics and of simulated annealing in optimisation.
