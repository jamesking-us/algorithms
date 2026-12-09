## The idea

**Gradient boosting** builds a model as a sum of many small, weak models, each one fitted to
the mistakes of the sum so far. Here the data is a set of points (x, y), the job is to
predict y from x, and the small models are **stumps**: trees with a single split, which say
"one value left of a threshold, another value right of it".

1. Start with the best constant: the mean of every y.
2. Work out the **residuals**, y minus the current prediction: what is still unexplained.
3. Fit a stump to the residuals, choosing the threshold and the two values that leave the
   smallest squared error.
4. Add the stump to the model, scaled down by the **learning rate**, and go back to step 2.

On screen the top plane holds the data and the **model** line: a flat line at first, then a
staircase that gains a step every round. The lower plane holds the residuals, one dot per
data point at the same x. The **stump** appears there as two flat pieces with a jump at the
threshold, and then every residual dot slides towards zero by the learning rate times the
stump's value at its x. The chart shows the mean squared error after each round.

## Why it works

For squared error, the residuals are exactly the direction in which each prediction should
move to lower the error fastest: the negative **gradient** of the error with respect to the
predictions. Fitting a stump to the residuals is a step of gradient descent, taken not in
the space of parameters but in the space of functions, and restricted to functions a stump
can express. Since the stump fits the residuals at least as well as the zero function does,
adding a fraction of it can only lower the training error, so the chart goes down every
round.

The learning rate decides how much of each step is taken. In **A wave, learning rate 0.5**
the error falls from 3.11 to 0.41 in eight rounds. **Learning rate 1: fast, and chasing
noise** adds whole stumps and reaches 0.22 in the same eight rounds, with a staircase that
bends to single points. **Learning rate 0.15: slow and steady** is still at 1.18 after ten
rounds; each stump only nudges the model, and many more rounds would be needed. Small steps
are slower, but they let later stumps correct earlier ones instead of being locked in, which
is why they usually generalise better.

## Cost

| Measure | Cost |
|---|---|
| One stump | O(n²) here: n thresholds, each scored over n points; O(n log n) with sorting and running sums |
| Training | rounds × the cost of one stump |
| Prediction | O(rounds) per point: one comparison per stump |
| Memory | O(n + rounds) |

## Pitfalls

- **It overfits if you let it.** The training error keeps falling, so it says nothing about
  when to stop. Hold back some data and stop when the error on it stops falling.
- **The learning rate and the number of rounds trade off.** Halving the rate needs roughly
  twice the rounds for the same fit.
- **Squared error chases outliers.** In **One outlier gets its own stumps** a single point
  far above its neighbours has a large residual every round, so thresholds 4.9 and 5.7
  appear again and again to wall it off. A loss such as absolute error or Huber, whose
  gradient does not grow with the size of the miss, is calmer.
- **Ties between thresholds.** This implementation keeps the first of several equally good
  thresholds, from left to right; a different rule gives a different staircase.
- **When every x is equal** no stump can split anything, and the mean is already the best
  model; the run stops with a note.

## In practice

Gradient-boosted trees (XGBoost, LightGBM, CatBoost, scikit-learn's
HistGradientBoosting) are the usual winners on tabular data: prices, risk scores, search
ranking, click prediction. They use deeper trees than stumps, add **shrinkage** (the
learning rate shown here), fit each tree on a random sample of rows and columns, and bin
feature values into histograms so that finding a split is fast. Other losses plug into the
same loop: only the residual changes, into the gradient of the new loss.
