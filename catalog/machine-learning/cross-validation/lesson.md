## The idea

A model's error on the points it was fitted to is an optimistic guide to its error on new ones:
a flexible enough model can pass through every training point and still be wrong everywhere
else. The honest test is points the model never saw. When data is scarce, holding many of them
back is expensive, and **k-fold cross-validation** makes every point serve both purposes.

Shuffle the points and deal them into k groups, the **folds**, like cards. Hold out the first
fold, fit the model to the other k − 1, and measure its error on the held-out fold. Do the same
for every fold in turn and average the k errors. Each point is used for fitting k − 1 times and
for testing once. Repeating with several shuffles and averaging reduces the luck of the deal.
With k equal to the number of points it is **leave-one-out**: every model is fitted to all points
but one.

Here cross-validation chooses the degree of a polynomial fitted by least squares to 16 noisy
points of a smooth curve. Too low a degree cannot follow the curve; too high a degree follows the
noise. Twenty more points were held back from the start, never used by cross-validation, to
check its choice.

On screen the **data** plane shows the 16 points coloured by their fold and the 20 held-back
points as diamonds. For each degree it draws the fit to all 16 points, then, fold by fold,
lights up the held-out points and draws the fit made without them. The **errors** table and the
**mean squared error** chart (on a logarithmic scale) give, for every degree, the error on the
points fitted, the cross-validated estimate and the error on the held-back points.

The last input is different: twelve features and a target that are all pure noise, a regression
on two chosen features, and the **correlation with y** table showing which features were chosen
with and without each fold.

**What is real and what is a stand-in.** The folds, the fits and every error are computed as
shown. The data is synthetic: a sine curve plus Gaussian noise of standard deviation 0.3, so the
best possible mean squared error on new points is about 0.09.

## Why it works

A held-out fold is a small independent sample of new points for the model fitted without it, so
its error is an unbiased estimate of the error of that model. The k models are fitted to slightly
less data than the final one, which makes the estimate a little pessimistic, the more so the
smaller k is. Averaging over k folds reduces the variance that a single held-out set would have.

**Four folds choose degree 3, as the held-back points would.** The training error falls with every
degree, from 0.54 for a constant to 0.03 for degree 7. The cross-validated error falls to 0.066 at
degree 3 and then rises again, to 2.3 at degree 7, where a fit to 12 points swings wildly between
them. The held-back points agree: their error is lowest at degree 3, 0.097, close to the noise
floor.

**Two folds, three shuffles: models on half the data, and curves that disagree.** With two folds
each model sees only 8 of the 16 points, and a degree-5 polynomial through 8 points is nearly an
interpolation. The estimate explodes to over 300 for high degrees, far above the 0.11 that the
full fit actually achieves on new points: two folds are pessimistic. Each shuffle draws a
different validation curve; their average still picks degree 3.

**Leave-one-out: sixteen folds of one point each.** Every model sees 15 of the 16 points, so the
estimate is close to what the full fit will do, and since every point is left out once whatever
the shuffle, there is only one possible result. It picks degree 3 again, with 0.070. It costs 16
fits per degree instead of 4.

**Features chosen before splitting: pure noise looks predictive.** With 20 points and 12 features
of noise, the two features most correlated with y over all 20 points look useful by chance. If
they are chosen first and only the regression is cross-validated, the estimate is 0.59, much
better than guessing the mean. If the choice is made again inside each fold, without the held-out
points, the estimate is 1.19. On 200 new points the leaky model's error is 1.28, and guessing the
mean scores 1.15: the honest estimate was right, and nothing here predicts anything.

## Cost

| Measure | Cost |
|---|---|
| k-fold cross-validation | k fits, each on (k − 1)/k of the data, and k evaluations |
| r repeats | r · k fits |
| Leave-one-out on n points | n fits (for least squares there is a shortcut needing one) |
| Choosing among d settings | d times the above |

## Pitfalls

- **Everything learnt from data belongs inside the folds.** Feature selection, scaling, filling in
  missing values, choosing thresholds: if any of it sees the held-out fold, the estimate leaks,
  as the fourth input shows.
- **The estimate used to choose is optimistic about the choice.** Picking the best of many degrees
  by their cross-validated error makes that error a slight underestimate. Reporting it needs data
  outside the whole procedure, like the held-back points here, or a second, nested
  cross-validation.
- **Few folds are pessimistic, many are expensive.** Two folds train on half the data, as in the
  second input. Five or ten folds are the usual compromise.
- **Points are assumed independent.** If the same patient, user or time period appears in two
  folds, the held-out fold is not new. Group the folds by patient or split by time.
- **Small data, noisy estimates.** In the first input the cross-validated error at degree 3 is
  0.066 while the held-back points give 0.097: sixteen points do not pin it down.
- **Synthetic data.** A sine curve with known noise makes the right answer checkable; real data
  has no noise floor to compare against.

## In practice

Holding out part of the data to judge a fitted model is old practice in statistics; the
systematic k-fold form was described by Stone (1974) and Geisser (1975), and Kohavi (1995)
compared its variants for classifiers and recommended ten folds. The leakage of the fourth input
was documented in the analysis of gene expression data by Ambroise and McLachlan (2002), where
published error rates near zero came from choosing genes before cross-validation. Every
machine-learning library provides k-fold, grouped and time-ordered splitters and pipelines that
keep preprocessing inside the folds. The topics on linear regression and ridge regression show the
fit used here; the topic on double descent shows what happens to test error as models grow past
the point where they can interpolate.
