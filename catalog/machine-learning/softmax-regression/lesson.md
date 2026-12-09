## The idea

**Softmax regression** (multinomial logistic regression) is logistic regression for more
than two classes. Every class k gets its own linear **score**, z_k = w_x·x + w_y·y + b, and
the **softmax** turns the scores into probabilities:

p_k = e^(z_k) / (e^(z_1) + … + e^(z_K))

The predicted class is the one with the highest score. Training starts with every weight at
zero, which gives every class the same probability, and takes steps of **gradient descent**
on the **cross-entropy**: the average, over points, of −log of the probability the model
gives to the point's true class.

On screen the points are coloured by their class. Every few epochs (passes over the data)
the plane redraws each class's **decision region**, the part of the plane where that class
scores highest, as an outline in the class's colour. The table holds each class's three
weights, Variables shows how many points are currently misclassified, and the chart shows
the cross-entropy after every epoch.

## Why it works

The slope of the cross-entropy has a simple form: for class k and one point, it is the
point's features times (p_k − 1) if k is the point's class, and times p_k otherwise. So
each step raises the true class's score at every point and lowers the others' in proportion
to the probability they wrongly took. The cross-entropy is a convex function of the
weights, so there are no local minima to get stuck in, and with a small enough learning
rate every step lowers it.

The chart starts at ln 3 ≈ 1.10 in every input: with all weights zero, each class gets
probability 1/3 at every point. In **Three separate blobs** the regions settle quickly and
the loss falls to 0.044 in 40 epochs. In **Overlapping classes** a point of class 1 and a
point of class 3 sit among other classes' points; no straight boundaries can separate them,
so two mistakes remain and the loss levels off near 0.38.

The boundary between two classes j and k is where z_j = z_k, which is a straight line, so
every region is a convex polygon: the plane cut by one line per rival class. In **Three
classes in a row: the middle one gets a band** the middle class's region is a tapering strip
between two lines that would meet just above the top of the plane.

## Cost

| Measure | Cost |
|---|---|
| One epoch | O(n · K · d): a score per point, class and feature |
| Training | epochs × one epoch |
| Prediction | O(K · d) per point |
| Memory | O(K · d) for the weights |

## Pitfalls

- **Overflow.** e^z overflows for large scores. Subtract the largest score from all of them
  before exponentiating; the probabilities do not change. The cross-entropy here is computed
  as log-sum-exp minus the true score, so it never takes the log of zero.
- **One weight vector too many.** Adding the same vector to every class's weights changes
  no probability, so the weights are not unique; the gradient here never moves that shared
  part, since the slopes of all classes add up to zero.
- **Separable data has no minimum.** If the classes can be split perfectly, the loss keeps
  falling as the weights grow without bound. Stop early or add a penalty on the weights.
- **The learning rate.** Too large and the loss jumps around; too small and it crawls.
- **Linear boundaries only.** Curved boundaries need extra features (squares, products) or a
  neural network, whose last layer is usually exactly this.

## In practice

Softmax is the output layer of almost every neural network classifier, from digit
recognisers to language models choosing the next word among tens of thousands. On its own,
softmax regression is a fast, well-understood baseline for text classification and other
problems with many sparse features. Libraries minimise the same cross-entropy with
quasi-Newton methods (L-BFGS) or stochastic gradient descent on small batches, usually with
an L2 penalty.
