## The idea

**Logistic regression** separates two classes with a straight line, like the perceptron, but
it answers with a **probability** instead of a flat yes or no. A point (x, y) gets a score

z = w1·x + w2·y + b

and the score is squeezed into the range 0 to 1 by the **sigmoid** function,
σ(z) = 1 / (1 + e^(−z)). The result p = σ(z) is read as the probability that the point is
class 1. On the line z = 0 the probability is one half; far on one side it approaches 1, far
on the other 0.

To learn the weights we need a measure of how wrong the probabilities are. The standard one
is **log loss**: a class 1 point costs −log p and a class 0 point costs −log(1 − p). A
confident right answer costs almost nothing, a hesitant one costs a little, and a confident
wrong answer costs a great deal. The weights are found by **gradient descent** on the
average loss: each epoch, work out how the loss changes with each weight and move every
weight a small step downhill.

On screen blue points are class 0 and orange points are class 1. The **boundary** is the
line where p is one half, redrawn after every epoch. The chart follows the loss. Variables
shows **mistakes**, the number of points on the wrong side of the line, whenever it changes.
The weights start at zero, so at first there is no line, every probability is one half and
the loss is log 2 ≈ 0.693. A score of exactly zero counts as class 0, which is why the count
of mistakes starts at the number of orange points.

## Why it works

The gradient has a simple form. For each weight it is the average over the points of

(p − label) × that weight's input

with inputs x for w1, y for w2 and 1 for b. Each point pulls on the line in proportion to
how wrong its probability is: a point the model already has right barely pulls at all.

The average log loss is **convex**: one valley, no false bottoms. So a small enough step
always goes down, and wherever gradient descent settles is the best there is.

Whether it settles depends on the data. In **Overlapping classes** no line gets every point
right. The loss falls to about 0.31 and stays there, with two points on the wrong side: this
is a true minimum, and the probabilities near the line are honestly uncertain. In **Two
classes with a gap** the mistakes reach zero at epoch 21, where a perceptron would stop, but
the loss keeps falling, from 0.11 then to 0.07 by epoch 40. Once every point is on its own
side, making all the weights larger makes every probability more confident and every one of
them is right, so the loss can always be lowered further. There is no bottom to reach; the
line stops turning while the weights grow.

## Cost

| Measure | Cost |
|---|---|
| One epoch | O(n): one sigmoid per point (O(n·d) with d features) |
| Epochs | depends on the learning rate and the data |
| Memory | O(d): the weights |

Unlike linear regression there is no formula for the answer. It has to be found by
iteration.

## Pitfalls

- **Learning rate too large.** **Learning rate too large: the loss jumps** uses the
  overlapping data with a rate of 4 instead of 0.5. The first step makes the loss worse than
  no line at all, and from then on it climbs out of the valley as often as it descends: the
  boundary swings, the count of mistakes goes up and down, and after 30 epochs the loss is
  0.65 where the gentle run reached 0.31.
- **log(0).** A confident wrong answer makes p round to exactly 0 or 1, and the textbook
  formula then asks for the logarithm of zero. This code computes log(1 + e^(−m)) instead,
  where m is the score seen from the correct class's side: the same number, and always
  finite.
- **Separable data and runaway weights.** As above, the weights grow for as long as you
  train, and the probabilities become more extreme than the evidence justifies. Add a
  penalty on large weights (**regularisation**) or stop early.
- **Loss and mistakes are different measures.** The loss can fall while the number of
  mistakes stays the same, and the other way round. Decide which one you care about.
- **A straight boundary only.** XOR is as impossible here as for the perceptron. Curved
  boundaries need extra features, such as x·y, or a network.
- **One half is a choice.** When one kind of mistake is costlier than the other, put the
  threshold somewhere else.

## In practice

Logistic regression is the baseline that every other classifier has to beat. It is fast,
its probabilities are usually trustworthy, and each weight can be read as how much a feature
counts for or against, which is why medicine and credit scoring still rely on it. Libraries
fit it with faster methods than plain gradient descent (L-BFGS, Newton's method), and with
stochastic gradient descent when there are millions of features, as in predicting clicks.
With more than two classes the sigmoid becomes the **softmax**. That is also the last layer
of nearly every neural network that classifies: logistic regression on features the earlier
layers have learned.
