## The idea

A **denoising diffusion model** generates data by learning to undo noise. It has two
processes.

1. **Forward (noising).** Take the data and, level after level, shrink every point a
   little and add a little Gaussian noise: x ← √(1 − β) · x + √β · noise. The amounts β
   follow a **schedule**, here a straight line from **beta_first** to **beta_last**. After
   enough levels nothing of the data is left; every point is a draw from a standard
   Gaussian. The fraction of the original that survives to level t is the running product
   of (1 − β), shown as **signal left**.
2. **Backward (sampling).** Start from fresh Gaussian noise and walk the levels in reverse.
   At each level, move each sample along the **score**, the direction in which the noised
   data at that level become more likely, undo the shrinking, and add a smaller amount of
   noise back: x ← (x + β · score) / √(1 − β) + √β · noise. The last step adds no noise.

On screen the first plane shows the data being noised. The second plane shows the data
again as diamonds, for reference only, and the samples as dots that start as noise and
walk back. The chart plots, for both processes, the mean squared distance from each point
to the nearest data point (shrunk as that level shrinks the data): it rises during noising
and falls during sampling.

**What is real and what is a stand-in.** The schedule, the noising and the sampling update
are the real algorithm. The score is not learned here. A real model trains a neural network
to predict the noise in a noised example, which amounts to estimating the score. In this
topic the data are a dozen known points, so the noised data at any level are exactly a
mixture of Gaussians, one centred on each shrunken data point, and the code computes the
score of that mixture in closed form. No network is trained.

## Why it works

Adding a small amount of Gaussian noise is a step whose reverse is also, very nearly, a
small Gaussian step, and the mean of that reverse step is fixed by the score of the noised
data. So if the score is known at every level, the chain can be run backwards from pure
noise, which is easy to sample, to the data distribution, which is not. The score here
points from a sample towards a weighted average of the shrunken data points, with nearer
points weighing more. At high noise all points weigh about the same and the sample drifts
towards the middle; as the noise falls, the nearest points take over and the sample
commits to one part of the shape.

**A ring, 40 small steps** noises twelve points on a ring of radius 1.6 with β rising from
0.002 to 0.2. After 40 levels the signal left is 0.013 and the ring is a blob. Sixteen
samples then start as noise, 2.6 squared units from the data on average, and walk back:
1.64 at level 32, 0.40 at level 16, and 0 at level 0. Every sample ends on the ring.

**The same ring in 4 coarse steps: the samples stop short** uses β from 0.4 to 0.8. The
noising still destroys the ring (signal left 0.019), but the backward update is only
right for small steps. The samples end 0.2 squared units from the data on average,
scattered inside and between the ring's points instead of on them. In the last step the
noise level is still large, so each sample is pulled to an average of several neighbouring
points and not to one of them.

**Another seed: different samples of the same ring** changes only the random numbers. The
samples take different routes and land on different points of the ring (seven on the left
half instead of four). The shape is the same; the samples are not.

**Two clusters, eight points and four** shows that sampling follows the data's proportions
without being told them: ten of the sixteen samples end in the cluster of eight and six in
the cluster of four.

## Cost

| Measure | Cost |
|---|---|
| Noising n points through T levels | O(T · n) |
| Sampling k points, exact score over n data points | O(T · k · n) |
| Memory | O(n + k + T) |

In a real model the score is one evaluation of a large network, so generating one sample
costs T network evaluations. That is the main cost of diffusion models, and the reason so
much work goes into samplers that need tens of steps instead of a thousand.

## Pitfalls

- **Here the samples land exactly on data points.** With the exact score of a finite data
  set, the last step moves each sample onto (in the limit of small steps) one of the
  twelve points: the "model" has memorised its data and can produce nothing else. This is
  a property of the stand-in. A learned network cannot represent that score exactly; what
  it learns is smoother, which is why a real model produces new examples, and also why it
  can reproduce training examples when it fits too closely.
- **Too few steps.** The second input fails for that reason alone. Fewer steps need a
  different update, not just larger β.
- **The schedule must finish the job.** If the signal left at the last level is not near
  0, the forward process does not end in pure noise, and starting the backward process
  from pure noise starts it in the wrong place.
- **The chart's distance is not the training loss.** A real model is trained on how well
  it predicts the noise; the distance to the nearest data point is used here only because
  the data are known.
- **Two dimensions hide the difficulty.** In the plane, a dozen points and a formula are
  enough. Images have hundreds of thousands of dimensions, and the score must be learned
  from examples.

## In practice

Sohl-Dickstein and colleagues introduced diffusion models in 2015; Ho, Jain and Abbeel
(2020) made them practical with a simple noise-prediction loss, and Song and colleagues
showed the link to score matching and differential equations. They are now the standard
way to generate images, audio and video, and are used for molecules and robot motions.
Production systems run the process in a compressed latent space, steer it with a text
description (guidance), and use samplers or distilled models that need a few dozen steps
or fewer.
