## The idea

Given points that roughly follow a trend, **linear regression** finds the straight line
y = w·x + b that fits them best. "Best" needs a measure, and the usual one is the **mean
squared error**: for each point take the vertical distance from the point to the line (its
**residual**), square it, and average over all points.

This lesson finds the line by **gradient descent**, the method that also trains neural
networks:

1. Start with any line; here the flat one, w = 0 and b = 0.
2. Work out the **gradient**: how fast the error would grow if w grew a little, and the same
   for b.
3. Change w and b by a small multiple of the gradient in the opposite direction. The
   multiple is the **learning rate**.
4. Repeat.

On screen the balls are the data and the line is the current fit, redrawn after every step.
The chart follows the error, and Variables shows w (the slope) and b (the height where the
line crosses x = 0).

## Why it works

For a point (x, y) the residual is r = w·x + b − y, and the two parts of the gradient are

- for w: the mean of 2·r·x,
- for b: the mean of 2·r.

Seen as a surface over all possible (w, b), the error is a **bowl**: it curves upward in
every direction and has exactly one lowest point. The gradient points uphill, so a short
enough step against it always lowers the error, and the gradient shrinks as the bottom gets
near, so the steps shrink with it. In **A clean trend** the line swings towards the points
in the first few steps and then creeps: the chart falls fast and flattens.

At the bottom of the bowl both parts of the gradient are zero. Those two equations can be
solved directly, giving the **closed form**:

w = Σ (x − x̄)(y − ȳ) / Σ (x − x̄)², b = ȳ − w·x̄

where x̄ and ȳ are the means. **Compared with the exact answer** runs gradient descent and
then draws this line on top. After 40 steps the two agree on w to four digits and on b to
three: gradient descent never arrives exactly, it gets as close as you have patience for.

**Noisy data: the error cannot reach zero** settles at an error of about 1.08. That is not a
failure to converge. No straight line passes through scattered points, and the error that
remains measures the scatter.

## Cost

| Measure | Cost |
|---|---|
| One step | O(n): one pass over the points |
| Steps needed | depends on the learning rate and on the shape of the bowl |
| Closed form, one feature | O(n) |
| Memory | O(1) beyond the data |

With d features instead of one, a step costs O(n·d) and solving exactly costs O(n·d² + d³).
That is why gradient descent takes over when d is large.

## Pitfalls

- **Learning rate too large.** A step that is too long jumps across the bowl and lands
  higher up the other side. For this data the limit is a rate of about 0.37, and **Learning
  rate too large: each step overshoots further** uses 0.385: the slope flips between too
  steep and too shallow, a little further each time, and the error grows without end.
- **Learning rate too small.** Every step goes downhill but covers almost no ground.
- **Features on awkward scales.** The bowl is steeper along w than along b by a factor of the
  mean of x². If x ran from 1000 to 1010 the bowl would be a narrow ravine: the rate must be
  tiny to suit the steep side, and the line would then need billions of steps to settle.
  Subtract the mean of x and divide by its spread first. The inputs here are centred on zero
  for this reason.
- **Outliers.** Squaring makes one far-off point count for more than many near ones.
- **Stopping after a fixed number of steps**, as this code does, says nothing about whether
  the fit is done. Real code stops when the error stops improving.
- **A line always fits.** The method returns a w and b for any data, including data that
  follows a curve. Look at the residuals before trusting the line.

## In practice

For a straight line through one feature, nobody uses gradient descent: the closed form is
exact and takes one pass. Libraries solve the many-feature case with a QR or Cholesky
factorisation. Gradient descent earns its place when there are too many features or too many
points for that, usually as **stochastic gradient descent**, which estimates the gradient
from a small random batch of points at each step. The loop shown here, predict, measure the
error, take its gradient, step, is the same loop that fits logistic regression and neural
networks; only the model and the error change. **Ridge** and **lasso** regression add a
penalty on large weights to the error and are fitted the same way.
