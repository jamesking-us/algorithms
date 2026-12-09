## The idea

The **cross-entropy method** searches by sampling. It keeps a probability distribution over
candidate answers, here a Gaussian with a mean and a spread along each axis, and repeats
three steps:

1. **Sample** a population from the Gaussian.
2. **Select** the elite: the best few samples.
3. **Refit** the Gaussian to the elite: its new mean is their mean, its new spread their
   standard deviation, optionally blended with the old values by a smoothing weight.

Generation by generation the distribution moves towards good regions and narrows. When the
spread is close to zero, the mean is the answer.

The normal samples come from the **Box-Muller** transform, which turns two uniform numbers
`u` and `v` into two independent standard normal ones:

`z₁ = √(−2 ln u) · cos(2πv)        z₂ = √(−2 ln u) · sin(2πv)`

On screen the landscape is drawn in relief; higher is better. The diamond labelled **mean** is
the Gaussian's centre, and the yellow ellipse marks two spreads from it in each direction,
where most samples land. Each generation's samples appear as dots: the elite in green, the
rest grey. The chart plots the best sample of each generation and the height at the new mean.

## Why it works

The elite are, by definition, in the better part of what was sampled, so their mean is
usually higher than the old mean, and their spread is smaller than the old one because they
are clustered where the landscape is good. The method is named after the **cross-entropy**
(Kullback-Leibler divergence) it minimises: fitting the Gaussian to the elite by maximum
likelihood is the same as making it as close as possible to the distribution of the elite.

It needs only heights, no slopes, and it moves the whole distribution at once, which lets it
skip over small bumps that would trap a local search. The landscape has a lower hill (height
0.6) at (0.3, 0.3) and a taller one (height 1.0) at (0.66, 0.64).

**A wide start: it finds the taller hill** starts between the hills with a spread of 0.2,
16 samples and an elite of 4, with smoothing 0.8. The first generation lands samples on both
hills; three of the four elite are on the taller one, and from the second generation all of
them are. By the fifth generation the mean is on the summit. The spread shrinks to about
0.0005, and the height at the mean ends at 1.001.

**A narrow start beside the lower hill: it collapses there** starts near the lower hill with a
spread of only 0.08. No sample comes near the taller hill, so the elite all lie on the lower
one, and the Gaussian collapses there at a height of 0.607. This is the cross-entropy method's
typical failure: it converges, confidently, to whatever the first generations happen to see.

**An elite of one: the spread vanishes at once** uses the same start as the wide one, but keeps
only the single best sample. The standard deviation of one point is zero, so after one
generation every later sample is the same point. The search stops at the first generation's
best sample, 0.888, never to move again.

## Cost

| Measure | Cost |
|---|---|
| Evaluations per generation | N, the population size |
| Selection | O(N log N) to sort; an insertion sort here |
| Refit | O(elite · d) for a diagonal Gaussian, O(elite · d²) for a full one |
| Memory | O(N · d) for the population |

The method is easy to run in parallel, because all samples in a generation are independent.

## Pitfalls

- **Premature collapse.** The spread can shrink faster than the mean moves, freezing the
  search too early, as in the narrow start. Smoothing, a minimum spread, or added noise helps.
- **An elite too small.** With one or two elite samples the spread is estimated from almost
  nothing and can vanish at once.
- **An elite too large.** With most of the population kept, the distribution barely moves.
  A tenth to a fifth of the population is typical.
- **Samples off the map.** Clamping them to the edge, as here, piles samples on the border.
- **`ln 0`.** Box-Muller needs `u > 0`; this version uses `1 − u` so the logarithm is finite.

## In practice

The cross-entropy method began as a way to estimate the probability of rare events in
simulation and was then turned into an optimiser. It is popular in reinforcement learning,
where it tunes the parameters of a policy from episode returns, and in model-predictive
control (for example in PETS and similar planners), where it searches over action sequences.
CMA-ES refines the same idea with a full covariance matrix that adapts its shape and step
size, and is a standard tool for hard continuous optimisation.
