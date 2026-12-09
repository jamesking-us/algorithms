## The idea

Fitting a model means minimising its error over the whole data set. Gradient descent computes
the slope of that error exactly, which takes a pass over every data point, and then takes one
step. **Stochastic gradient descent (SGD)** estimates the slope from a small random
**minibatch** of points and steps at once. Many cheap, noisy steps usually beat a few exact
ones.

Here the model is a line `y = w·x + b` and the error is the mean squared error. For a batch
`B` the slope is

```
∂E/∂w = (2/|B|) · Σ (w·xᵢ + b − yᵢ)·xᵢ        ∂E/∂b = (2/|B|) · Σ (w·xᵢ + b − yᵢ)
```

Each **epoch** shuffles the points (with the shared seeded generator, so every language
draws the same order) and cuts the shuffled list into consecutive batches. After every batch,
`w` and `b` take a step of size `rate` against that batch's slope.

On screen the points in the current batch are yellow. The light blue line is the minibatch
fit, updated after every batch; the orange line is full-batch gradient descent, which takes one
exact step per epoch at the same rate. The chart plots the error of both over the whole data
set, the minibatch curve with one point per batch.

## Why it works

A random batch's slope is an **unbiased** estimate of the true slope: averaged over all the
batches it could have drawn, it is exactly the full gradient. So the steps go downhill on
average, and early on, when the true slope is large compared with the noise, almost every
step helps. An epoch of SGD makes `n / batch` updates for the same work as one full-batch
step.

The noise has a price near the bottom. There the true slope is small but the batch slopes are
not, because each batch prefers its own best line. With a fixed rate, the fit keeps jumping
around the optimum instead of settling on it.

The twelve points are the same in every input. The least-squares line has an error of 0.097.

**Batches of three: four steps per pass** makes 40 updates in ten epochs. After the first
epoch the minibatch fit is already ahead of full-batch descent, and it ends at an error of
0.127 against 0.200. Its curve wobbles between about 0.10 and 0.13 towards the end.

**One point at a time: fast and noisy** uses batches of one: 12 updates per epoch. It gets
low quickly, but each step chases a single point and the error jumps: near the end it
climbs from 0.10 to 0.27 within seven updates. After five epochs it is at 0.136, while full-batch descent
has only reached 0.268.

**One at a time with a falling rate: it settles** is the same run with the rate divided by
`1 + 0.5·epoch`, so it falls from 0.3 to 0.1 by the fifth epoch. The jumps get smaller as the
rate falls, and it ends at 0.118, lower and steadier than with the fixed rate.

## Cost

| Measure | Cost |
|---|---|
| One update | O(batch · d) |
| One epoch | O(n · d), the same as one full-batch step |
| Memory | O(d) for the parameters, plus the shuffled order |

For convex problems with a rate falling like `1/t`, the expected error after `t` updates
falls like `1/t`, independent of `n`. That independence is why SGD dominates when `n` is in
the millions.

## Pitfalls

- **A fixed rate never settles.** The fit hovers in a cloud around the optimum whose size is
  proportional to the rate. Decay the rate, or average the recent iterates.
- **Rate too high.** A single unlucky batch can throw the fit far away, and with batches of
  one this happens sooner.
- **Not shuffling.** Sorted data gives batches that all lean the same way for a long time.
- **Judging by one batch's error.** The noisy curve is the error of the whole data set
  measured after each update; in real training that is too expensive and people plot a moving
  average of batch errors instead.
- **Unscaled features.** If `x` ranges over thousands while `b` is near 1, one rate cannot suit
  both parameters.

## In practice

Nearly every neural network is trained by a variant of minibatch SGD, typically with batches
of 32 to a few thousand chosen to fill a GPU. Momentum and Adam (see their own lesson) smooth
the noisy steps, and learning-rate schedules (step decay, cosine, warm-up) replace the simple
`1/(1 + decay·epoch)` used here. Linear models on very large data sets, such as the ones in
scikit-learn's `SGDClassifier` and Vowpal Wabbit, use plain SGD.
