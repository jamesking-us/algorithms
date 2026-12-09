## The idea

A **Gaussian mixture** explains a set of numbers as coming from k bell curves at once. Each
curve has a **mean** (where it is centred), a **variance** (how wide it is) and a **weight**
(what share of the data it accounts for). Fitting one is a chicken-and-egg problem: if we
knew which curve each point came from, we could fit each curve to its points; if we knew the
curves, we could tell which point came from where. **Expectation-maximisation** (EM)
alternates between the two:

1. **E step.** For every point, work out each curve's **responsibility** for it: the curve's
   weighted height at the point, divided by the total height of all curves there. A point's
   responsibilities add up to 1.
2. **M step.** Refit every curve using all the points, each counted with that curve's
   responsibility for it: the weighted mean, the weighted variance, and the curve's total
   responsibility divided by n as its new weight.

On screen the data sits along the bottom of the plane, coloured by the curve that claims it
most. Each curve is drawn in its own colour with a diamond on its peak, and the **Mixture**
line is their sum, the density the model believes the data came from. The responsibility
table has one row per curve and one column per point; the parameters table holds each
curve's mean, variance and weight. The chart shows the **log-likelihood** after each
iteration: the sum, over points, of the log of the mixture's height there, which is how
plausible the data is under the model. After two iterations in full, the responsibilities
are worked out without being drawn, to keep the run short.

## Why it works

EM never lowers the log-likelihood. The E step builds a lower bound on the log-likelihood
that touches it at the current parameters; the M step finds the parameters that maximise
that bound, which can only raise the log-likelihood too. So the chart climbs every
iteration, and the run stops when it climbs by less than the tolerance.

The climb can be slow and then sudden. In **Two groups, both curves started in the middle**
both curves start wide and almost on top of each other at 4 and 5, so they barely tell the
points apart; for ten iterations the log-likelihood creeps up from −24.5, then the curves
separate and it jumps to −16.9, with means 2.1 and 7.2. **Three groups, every curve started
on the left** needs fifteen iterations before the three curves sit on the three groups, at
1.7, 5.1 and 8.6.

## Cost

| Measure | Cost |
|---|---|
| E step | O(n · k): one curve height per point and curve |
| M step | O(n · k) |
| Iterations | from a handful to many; slow when curves overlap |
| Memory | O(n · k) for the responsibilities |

## Pitfalls

- **Local maxima.** EM only climbs, so it stops on the first peak it reaches. In **A narrow
  group inside a wide one: EM settles for a worse split** the data is a tight cluster near 5
  with a sparse spread around it. One narrow curve on the cluster and one wide curve under
  everything would score about −22.5, but from this start EM splits the data into a left
  half and a right half, two wide curves at 4.1 and 5.9, and converges at −25.7. Run it from
  several starts and keep the best log-likelihood.
- **Collapse.** A curve that sits on a single point can shrink its variance towards zero and
  make the likelihood infinite. In **A curve on a lone point shrinks to the floor** the
  second curve claims only the point at 9.5, and its variance is held at the minimum of
  0.05. Without a floor (or a prior on the variances) the fit would blow up.
- **Underflow.** Curve heights far from a mean are tiny, and their ratios become 0/0. The
  responsibilities here are computed from logarithms, subtracting the largest before
  exponentiating.
- **k is your choice.** More curves always fit the data at least as well. Compare models
  with a score that charges for extra parameters, such as BIC.

## In practice

Gaussian mixtures are a soft version of k-means: each point belongs to every cluster with a
probability, and clusters can be wide or narrow. They model speaker voices, background
pixels in video, and the distribution of measurements in anomaly detection. EM itself is a
general recipe for fitting models with hidden variables: hidden Markov models (Baum-Welch),
missing data, and topic models all use it. Libraries start from a k-means solution, fit
full covariance matrices in many dimensions, and add a small constant to the variances to
prevent collapse.
