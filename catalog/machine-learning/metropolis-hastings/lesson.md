## The idea

Many problems in statistics need samples from a probability distribution whose density is
known only up to a constant: the shape is easy to compute, but the number that would make
it integrate to 1 is not. The posterior of a Bayesian model is the classic case.
**Metropolis-Hastings** draws such samples with a random walk, a **Markov chain**, built so
that in the long run it visits each region in proportion to its density.

From the current point x with density p:

1. **Propose** a point x' = x + a Gaussian step of standard deviation **step_size**.
2. Compute its density q. If q ≥ p, **accept**: move to x'. If q < p, accept with
   probability q / p (draw u between 0 and 1 and accept if u · p < q).
3. If rejected, **stay** at x, and count x again.

Every visited point, repeated or not, is one sample. The unknown constant cancels in q / p,
so it is never needed.

The target here is a sum of two bell curves, the **bumps**: a tall narrow one at −2 and a
lower, wider one at 2.5. On screen the **target** plane draws the density as a curve; the
diamond **x** is the current point and the dot **proposal** the point being considered, marked
as a rejected proposal when it is turned down. The **histogram** array counts the samples in each of **bins** equal
slices of the plane. The first **shown** steps are drawn one by one; after that the chain
runs unseen, and every **every** steps the histogram is brought up to date, x is redrawn,
and the **acceptance** chart adds the fraction of proposals accepted so far.

## Why it works

The rule is built to satisfy **detailed balance**: if the chain is distributed like the
target, the flow of probability from x to x' equals the flow from x' to x. Proposals are
symmetric (a step to the right is as likely as the same step to the left), so the flow
from x to x' is density(x) · proposal · min(1, q / p) = proposal · min(p, q), which is the
same both ways. A distribution that balances every pair of points is left unchanged by a
step, and under mild conditions the chain converges to it from any start.

The two bumps hold 0.8 and 0.6 of the total area (height times width), so 57% of the
samples should land left of 0.

**Well-sized steps: the histogram matches both bumps** uses steps of 1.5. About 58% of
proposals are accepted, and after 3000 steps the histogram has two peaks in the right
places: the tallest bar is the slice just left of −2 with 479 samples, and the second bump
peaks at 218. The split is 1904 to 1096, 63% on the left: right shape, but the proportion
between the bumps is the slowest thing to settle, because it depends on how many times the
chain crossed the gap between them.

**Tiny steps: almost all accepted, but the second bump is never found** starts at −2 with
steps of 0.1. Nearly every proposal is accepted (94%), which sounds good and is not: each
move is so small that the chain only diffuses about the first bump. All 3000 samples are
left of 0, and the histogram shows one bump. A high acceptance rate is not a sign of a good
sampler.

**Giant steps: most proposals are rejected** uses steps of 15, larger than the whole plane.
Most proposals land far out where the density is almost 0, so only 14% are accepted and the
chain sits still for long runs. Big jumps do cross between the bumps easily, so the split is
close to right (57%), but the bars are lumpy: the slice at 4.5 holds 48 samples and its
neighbour 6, because the chain stayed put there for dozens of steps.

**A start far out in the tail: burn-in and slow mixing** starts at 5.5 with steps of 0.5.
The 30 shown steps walk down to the right-hand bump: these early samples reflect the start,
not the target, and are usually thrown away (**burn-in**). Then, with small steps, crossing
the low valley between the bumps, near 0.3, is rare, and after 3000 steps only 38% of the samples are on the
left instead of 57%. The histogram has both bumps, but with the wrong sizes.

## Cost

| Measure | Cost |
|---|---|
| One step | O(1) evaluations of the density, plus the cost of the density itself |
| n samples | O(n) steps, but they are correlated: the effective sample size is smaller |
| Memory | O(1) for the chain; O(bins) for the histogram |

The real cost is the number of steps needed to forget the start (mixing), which depends on
the target and the step size.

## Pitfalls

- **Tuning the step size.** Too small and the chain diffuses slowly; too large and it rarely
  moves. A classic rule of thumb aims for about 23% acceptance in many dimensions and 44%
  in one; adaptive samplers tune the step during burn-in.
- **Multi-modal targets.** A random walk with small steps can stay in one bump for a very
  long time, as the tiny steps show; no diagnostic computed from a single run can reveal a
  bump it never visited. Run several chains from different starts.
- **Burn-in and correlation.** Early samples depend on the start, and successive samples are
  correlated, so 3000 steps are worth far fewer independent draws.
- **Asymmetric proposals.** If proposing x' from x is not as likely as x from x', the
  acceptance ratio must include the proposal densities (the Hastings correction);
  forgetting it samples the wrong distribution.
- **Repeated points count.** A rejected step must add x to the histogram again; skipping it
  over-represents the places where the chain moves easily.

## In practice

Metropolis and colleagues introduced the method in 1953 to simulate atoms in a fluid, and
Hastings generalised it in 1970. Markov chain Monte Carlo made Bayesian statistics
practical from the 1990s on: BUGS, JAGS, PyMC and Stan all rest on it. Modern samplers
replace the blind random walk with better proposals: Gibbs sampling updates one variable at
a time from its exact conditional, and Hamiltonian Monte Carlo (and its self-tuning variant
NUTS, used by Stan) follows the gradient of the density to make long moves that are still
accepted. Simulated annealing is the same accept/reject rule applied to optimisation.
