## The idea

The classical picture of model size is a U: too few parameters underfit, too many overfit,
and the best model is in between. **Double descent** is what happens when you keep going.
The test error falls, rises to a peak at the point where the model has just enough
parameters to fit the training data exactly, and then falls a second time as the model
grows beyond that point.

This topic produces the curve with the simplest model that has one: least squares. Twelve
training points are noisy samples of the curve sin(3x). The model is a weighted sum of
the first p Legendre polynomials (a constant, x, and so on up to degree p − 1), so p is
the number of **features** and of parameters. For each p in a sweep from 1 to 40 the
weights are fitted by least squares, and when several sets of weights fit equally well,
which is the case as soon as p exceeds the number of points, the one with the smallest
sum of squares is taken: the **minimum-norm** fit.

On screen the **data** plane shows the true curve, the training points and the current
fit; a fit that leaves the picture is drawn along its edge. The **error** chart plots two
numbers against the number of features: **train**, the mean squared error at the twelve
points, and **test**, the mean squared error against the true curve on a fine grid.

Everything shown is computed: the points come from the seeded generator, and each fit is
a linear system solved by Gaussian elimination. What stands in for "a model of growing
size" is a polynomial of growing degree. The effect was named for neural networks; this
is the linear case, where it can be worked out exactly.

## Why it works

With fewer features than points the fit cannot pass through every point, so it averages
the noise. With exactly as many features as points there is one set of weights that
passes through all of them, and least squares must take it, noise included. Forcing a
polynomial of degree 11 through twelve noisy points takes large weights, and between the
points and beyond the ends the curve swings far from the truth.

With more features than points, infinitely many fits pass through every point. The
minimum-norm rule picks the one with the smallest weights, and small weights mean a
gentler curve. The more features there are, the more ways there are to reach the points
without large weights. The constraint "pass through the noise" is the same; the price of
meeting it falls.

**Noisy data: test error spikes at twelve features and falls again.** The test error
falls from 0.52 to 0.017 at four features, then rises as the fit starts to chase the
noise, to 0.14 at ten features. At twelve the train error reaches zero and the test error
is 2.5; watch the fit hit the top and bottom of the picture. At fourteen it is 0.054, and
it drifts down to 0.030 at forty. The points are placed symmetrically, so the even and
the odd polynomials are fitted separately, which is why the error changes in pairs and
the peak covers thirteen features as well as twelve.

**No noise: the spike is gone.** The same points without noise. From six features on the
fit lies on the curve, through the twelve-feature fit that was so wild before. The peak
was made of noise: an exact fit is harmful only when what it fits exactly is wrong. Past
the threshold the error creeps up to 0.014, because the minimum-norm curve through twelve
points is not exactly sin(3x).

**A visible ridge penalty: the spike is flattened.** A penalty of 0.01 on the squared
weights (`machine-learning/ridge-regression`) makes the large weights of the exact fit too
costly. At twelve features the test error is 0.061 instead of 2.5, and the train error is
no longer zero. Everywhere else the curve barely changes.

**Ten points: the spike moves to ten features.** With ten training points the peak is at
ten and eleven features. It follows the number of training points, not any fixed model
size: it marks the **interpolation threshold**.

## Cost

| Measure | Cost |
|---|---|
| One fit, p features and n points | O(n · p · min(n, p) + min(n, p)³) |
| A sweep over s model sizes | s such fits |
| Memory | O(n · p) for the features |

With p at most n the p × p system (FᵀF)·w = Fᵀy is solved; with p above n the n × n
system (F·Fᵀ)·a = y and w = Fᵀa, which gives the minimum-norm weights directly.

## Pitfalls

- **Here the second descent does not win.** The lowest test error in the first input is
  0.017 at four features; at forty it is 0.030. This toy shows the peak and the recovery
  from it. It does not show a larger model beating the best small one, which is the part
  of the story that matters for large networks and has to be taken from the research.
- **The height of the peak is an accident of the draw.** With the settings of the first
  input and seeds 1 to 6 the peak is always at twelve features, but its height ranges
  from 2.5 (this input, seed 2) to 68. It also grows very fast with the number of points,
  because evenly spaced points and polynomials are a badly conditioned pair: into the
  thousands at sixteen points. With eight points there is no peak above the error of the
  one-feature fit. The location of the peak is the robust fact.
- **A polynomial is not a network.** The x axis here is the number of features of a
  linear model. In deep networks the same shape has been measured against width, against
  training time and against the amount of data, but the explanation is less settled.
- **Regularisation hides it.** The third input shows a modest ridge penalty removing the
  peak. Weight decay and early stopping do the same, so the curve is easy to miss in
  practice.
- **More data can hurt.** Because the peak sits where parameters equal points, adding
  training points to a model just above the threshold moves it towards the peak.
- **Minimum norm is a choice.** Beyond the threshold least squares does not single out a
  fit. Which one you get depends on the features and on how they are scaled.

## In practice

Peaks in the error of minimum-norm least squares at the interpolation threshold were
described in the statistical-physics literature on learning in the 1990s. Belkin, Hsu, Ma
and Mandal (2019) named double descent and connected it to the practice of training
networks far past the point where they fit their training data; Nakkiran and colleagues
(2019) measured it across widths, training epochs and data-set sizes. For linear models
the curve can be derived in closed form, and optimally tuned regularisation removes the
peak. The practical reading is narrow: the classical U is not wrong, it describes the
left half, and a model at the interpolation threshold is the one to avoid.
