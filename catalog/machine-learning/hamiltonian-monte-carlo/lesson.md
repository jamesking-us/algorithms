## The idea

Many questions in statistics come down to drawing samples from a probability density that can be
evaluated (up to a constant) but not sampled directly. **Markov chain Monte Carlo** builds a
chain of points that, run long enough, visits each region as often as the density says. The
topic on Metropolis-Hastings shows the basic version: propose a small random step, accept it with
a probability that keeps the right balance. Its weakness is that small steps make a slow,
diffusing walk, and large steps are mostly rejected.

**Hamiltonian Monte Carlo** (HMC) proposes far-away points that are still likely to be accepted.
It treats the position q as a puck on a landscape of height U(q) = −log p(q): the valleys are where
the density is high. Each step:

1. gives the puck a random **momentum** p, drawn from a standard normal distribution;
2. follows the frictionless motion for L steps of size ε with the **leapfrog** method: half a
   step of momentum, then alternating full steps of position and momentum, then a last half step;
3. accepts the end point with probability min(1, exp(H_start − H_end)), where
   H = U(q) + |p|²/2 is the total energy.

Exact motion keeps H constant, so every proposal would be accepted however far it travels. The
leapfrog only approximates the motion; its **energy error** decides the acceptance.

On screen the **target density** plane shows the density as a coloured field. Each trajectory is
drawn on it, as an accepted or a rejected path (see the legend), and each accepted HMC sample is
added as a dot; the random-walk Metropolis-Hastings chain, run on the same density with steps of
standard deviation 0.3, adds its accepted samples as diamonds. The **x of each sample** chart
traces both chains' x coordinate, and the **chains** table compares the share accepted, the mean
distance between consecutive samples, and the correlation between each sample's x and the next
one's.

**What is real and what is a stand-in.** The leapfrog, the acceptance rule and both chains are the
real algorithms. The densities are textbook test cases, a strongly correlated normal and a bent
"banana", in two dimensions, with gradients written out by hand. Thirty samples is enough to see
the behaviour, far too few to estimate anything.

## Why it works

The leapfrog has two properties that make the acceptance rule exact. It is **reversible**: run
it from the end point with the momentum flipped and it retraces the path. And it **preserves
volume** in the space of positions and momenta. Together they mean the only correction needed is
the energy error, and that error stays small for small steps because the leapfrog nearly
conserves energy over long trajectories instead of drifting. The momentum is then thrown away,
so the samples of q come from p(q).

**A well-tuned step: long moves, almost all accepted.** A normal distribution with correlation 0.9
is a long narrow valley along the diagonal. With ε = 0.25 and L = 10, the trajectories swing from
one end of the valley to the other: 29 of 30 are accepted, the largest energy error is 0.55, and
consecutive samples are on average 1.9 apart. The random walk accepts 66% of its steps but moves
only 0.2 per sample, 9.4 times less. Its x has a lag-one correlation of 0.66; HMC's is negative,
−0.46, because a long swing tends to land on the other side of the mean.

**A step near the stability limit: energy errors and rejections.** For this density the leapfrog
is stable only for steps below 2/√10 ≈ 0.632, the limit set by the valley's narrow direction.
With ε = 0.62 the trajectories oscillate across the valley with growing errors, up to 49 in
energy, and exp(H_start − H_end) is tiny: 21 of 30 are rejected, and the chain sits still.

**One leapfrog step per sample: no better than a random walk.** With L = 1, HMC is a random walk
with a gradient nudge (the Langevin algorithm). Every proposal is accepted, but each moves only 0.3
on average and the lag-one correlation is 0.80, worse than the random walk's 0.66. The momentum
has no time to carry the puck anywhere.

**A banana-shaped density: trajectories follow the curve.** The density is a normal in x with y
bent around a parabola. Trajectories of 15 steps of 0.15 curve along the banana, every one is
accepted, and HMC moves 6.9 times as far per sample as the random walk, which crawls along the
bend.

## Cost

| Measure | Cost |
|---|---|
| One HMC sample | L gradient evaluations and two density evaluations |
| One random-walk sample | one density evaluation |
| Memory | the position, the momentum and the gradient: O(d) for d dimensions |

HMC needs the gradient of log p, which automatic differentiation supplies. Its advantage grows
with the dimension: a random walk's step must shrink like d^(−1/2) to stay acceptable, while
HMC's step shrinks only like d^(−1/4), so far fewer samples are needed for the same precision.

## Pitfalls

- **ε and L must be tuned.** Too large a step and the leapfrog becomes unstable, as in the second
  input; too few steps and HMC degenerates into a random walk, as in the third. Too many steps
  waste gradients by circling back. Modern samplers tune ε during warm-up and choose L
  automatically.
- **The stable step is set by the narrowest direction.** One stiff direction forces a small ε
  everywhere. Rescaling the coordinates by an estimate of the density's spread (a mass matrix)
  is the usual cure.
- **Some shapes defeat any fixed step.** Densities whose curvature changes a lot from one region
  to another, such as funnels in hierarchical models, need reparametrisation; the sampler's
  divergence warnings say so.
- **Gradients are required.** HMC does not apply directly to discrete variables.
- **A stand-in problem.** Two dimensions, thirty samples, densities chosen for their shape. Real
  uses run thousands of samples in hundreds or thousands of dimensions, and check convergence
  across several chains.

## In practice

The method was introduced as "hybrid Monte Carlo" by Duane, Kennedy, Pendleton and Roweth (1987)
for lattice field theory in physics; Neal brought it into statistics for Bayesian neural networks
in the 1990s and wrote the standard introduction (2011). Hoffman and Gelman's No-U-Turn Sampler
(2014) chooses the trajectory length automatically and is the default sampler of the
probabilistic programming languages now widely used in Bayesian statistics. The topic on
Metropolis-Hastings shows the random walk used for comparison, and the topic on Verlet
integration shows the same leapfrog scheme simulating physical motion.
