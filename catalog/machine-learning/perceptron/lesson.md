## The idea

A **perceptron** sorts points into two classes with a straight line. The line is stored as
three numbers, two **weights** w1 and w2 and a **bias** b, and a point (x, y) is scored as

s = w1·x + w2·y + b.

A positive score means class 1, anything else class 0. The line itself is where the score is
zero. Learning the line takes one rule, applied to the points one at a time, in order:

- If the point is classified correctly, do nothing.
- If a class 1 point scored too low, **add** the point to the weights: w1 += x, w2 += y, b += 1.
- If a class 0 point scored too high, **subtract** it: w1 −= x, w2 −= y, b −= 1.

One pass over all the points is an **epoch**. The perceptron stops after an epoch with no
mistakes.

On screen, blue points are class 0 and orange points are class 1. Each point lights up as it
is scored. A misclassified point is marked while its correction is made, and the **boundary**
jumps to its new position. The chart counts the mistakes in each epoch. All three numbers
start at zero, so at first there is no line and every point is called class 0: the first
orange point is the first mistake. When an epoch passes cleanly the boundary changes colour.

## Why it works

A correction always helps the point that caused it. Adding a class 1 point to the weights
raises that point's own score by x² + y² + 1, which is positive; subtracting a class 0 point
lowers its score by the same amount. The line turns and shifts towards putting that point on
its proper side, though one correction may not be enough, and it may push other points to
the wrong side. That is why the count on the chart does not fall steadily.

It still has to end, as long as some line separates the classes. Suppose the best separating
line keeps every point at least a distance γ away (the **margin**), and every point lies
within a distance R of the origin, both measured with the bias counted as a third
coordinate that is always 1. Each correction moves the weights at least γ further along the
direction of that best line, and adds at most R² to their squared length. So after m
corrections the weights are at least m·γ long and at most √m·R long, and both can be true
only while

m ≤ (R / γ)²

This is the **perceptron convergence theorem**. The bound does not depend on the order of
the points, and it says the hard cases are the ones with a narrow margin. **Two classes with
a clear gap** needs 9 corrections over 5 epochs. **A narrow gap: many more corrections** has
the same number of points with much less room between the classes, and needs 32 corrections
over 10.

## Cost

| Measure | Cost |
|---|---|
| One epoch | O(n): one score per point (O(n·d) with d features) |
| Corrections, separable data | at most (R / γ)² |
| Corrections, any other data | no limit: it never stops by itself |
| Memory | O(d): the weights |

## Pitfalls

- **Data that no line separates.** The theorem promises nothing here, and the perceptron
  does not slow down or settle; it keeps swinging. In **One point of each class on the wrong
  side** two stray points are enough to stop it ever finishing an epoch cleanly. This code
  gives up at a limit on epochs and says so. A better fallback keeps the best weights seen
  so far (the **pocket algorithm**).
- **XOR.** In **XOR: no line can do it** each class sits in two opposite corners. No straight
  line has both orange corners on one side and both blue corners on the other, so a single
  perceptron cannot learn it however long it runs. This limit was a famous setback for early
  neural network research; the way past it is a second layer of units.
- **It stops at the first line that works**, which may pass very close to some points. A
  line with more room on both sides would be a safer guess for new points; support vector
  machines look for that line deliberately.
- **The answer depends on the order of the points.** A different order gives a different
  line, and a different number of corrections.
- **No measure of confidence.** A point just across the line and a point far beyond it get
  the same answer. Logistic regression replaces the hard decision with a probability.

## In practice

The perceptron dates from 1958 and is the unit that neural networks are built from: a
weighted sum followed by a decision. Modern networks replace the hard threshold with a
smooth function so that gradient descent can train many layers at once. The plain rule
survives where learning must be cheap and immediate: it handles one example at a time in
constant memory, so it suits streams of data, and an averaged version was for years a
standard tool for tagging words in text. Some processors predict which way a branch will go
with a perceptron per branch, updated by this same rule.
