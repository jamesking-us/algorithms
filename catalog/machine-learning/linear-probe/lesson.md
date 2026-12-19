## The idea

A **linear probe** asks what can be read from a layer of a network. Run many inputs
through the network, keep the layer's activations, and train the simplest classifier there
is, logistic regression (`machine-learning/logistic-regression`), to predict some
**property** of the input from those activations alone. If the probe is accurate on inputs
it was not trained on, the property is **linearly readable** at that layer: a single
straight cut through activation space separates the inputs that have it from those that
do not.

The network here is small and fixed; its weights are the input and are drawn in the
**network** picture. It takes a point (x, y) and has two hidden layers of four ReLU units:

- layer 1 holds ReLU(x), ReLU(−x), ReLU(y), ReLU(−y);
- layer 2 holds ReLU(x + y), ReLU(−x − y), ReLU(x − y), ReLU(y − x);
- the output is the first two minus the last two, |x + y| − |x − y|, which is positive
  exactly when x and y have the same sign.

Sixty random points train each probe (ten in one input) and sixty more, the **held-out
points**, test it. On screen those sixty are drawn on a plane, diamonds where the property
holds and dots where it does not, and the points the latest probe gets wrong are
highlighted. The **probe loss** chart shows each probe's training loss, and the
**accuracy** table has one row per layer: accuracy on the training points and on the
held-out points, then the same two numbers for a second probe trained on **shuffled**
labels. A held-out accuracy of 90% or more is highlighted as read.

The shuffled probe is the **control**. It sees the same activations and the same number
of each label, but the labels have been dealt out to the points at random, so there is
nothing to find. Whatever it scores on its training points, it scores by memorising.

**What is real and what is a stand-in.** The probes, their training and every accuracy
are real. The network is real but hand-built, not trained: it was chosen so that what
each layer holds can be written down, and the probes' answers checked against it.

## Why it works

A layer's activations are a point in a space with one axis per unit. Logistic regression
finds a direction in that space and a threshold along it. If the network has arranged its
activations so that the property grows along some direction, the probe finds that
direction; if the property is there only in a tangled form, a straight cut cannot follow
it and the probe fails. Comparing layers shows where in the network the tangle is undone.

**Same sign: unreadable at layer 1, readable at layer 2.** Layer 1's probe scores 52% on
held-out points, a coin flip. A weighted sum of layer 1 is some function of x plus some
function of y, and no such sum can tell whether two signs agree (it is the XOR problem).
Layer 2's probe scores 97%: ReLU(x + y) + ReLU(−x − y) is |x + y|, and the property is
linear in that. The last line on screen compares the probe's direction with the output's
weights: the cosine is 100%. Here the probe has found the direction the network itself
reads.

**Right half: readable at both layers, though the output does not use it.** "x is
positive" is read at 100% from either layer. But the output is the same for (x, y) and
(−x, −y), so it cannot depend on which half the point is in, and the cosine between the
probe and the output weights is 9%. The property is available in the activations and the
network does nothing with it.

**Ten training points: the probe fits shuffled labels too.** With ten points and five
adjustable numbers per probe, both probes reach 100% on their training points, and so do
both control probes on shuffled labels. Training accuracy has stopped meaning anything.
Held out, the real probes score 43% and 85% and the controls about 50%.

**Checkerboard: held in the layers, but no straight cut reads it.** The property is the
colour of a checkerboard with squares half a unit wide. Both layers hold x and y exactly
(x is the first unit of layer 1 minus the second), so the activations determine the
property completely. Yet the best probe scores 55%. A probe that fails shows that the
property is not laid out along a line, not that it is absent.

## Cost

| Measure | Cost |
|---|---|
| Collecting activations: n points, a layer of width w | one forward pass each, O(n · w) memory |
| Training one probe for e epochs | O(e · n · w) |
| Probing L layers, each with a control | O(L · e · n · w) |

The network is never trained or changed, which is why probing is cheap enough to run at
every layer of a large model.

## Pitfalls

- **Readable is not used.** The second input is the whole argument: a perfect probe for a
  property the output ignores. To show that a network uses a direction, change the
  activations along it and watch the output (`machine-learning/activation-patching`).
- **Not readable is not absent.** The fourth input: the information is all there, in a
  form a linear probe cannot reach.
- **A stronger probe can compute the answer itself.** Give the probe a hidden layer and
  it can read "same sign" from layer 1, by doing the network's work for it. The
  more capable the probe, the less its success says about the layer. This is the reason
  for keeping probes linear and for running a control.
- **Always run the control, and always hold points out.** With few training points or
  wide layers a probe fits anything. With ten points the shuffled labels are fitted
  perfectly on this seed and at 70% or more on others; with sixty, never above 73% on
  seeds 1 to 8.
- **Correlated properties.** A probe trained on one property will happily read a
  different one that goes with it in the data. The properties here are unrelated to one
  another; in real data they rarely are.
- **The threshold is a convention.** 90% is where this page draws the line. On seeds 1
  to 8 the layer-2 probe for "same sign" scores between 87% and 98%.
- **A hand-built network.** In a trained network nobody can write down what each layer
  holds; that is why probes are used, and also why their results are hard to verify.

## In practice

Probing classifiers were introduced for image networks by Alain and Bengio (2016) and
became a standard tool for asking what language models encode: part of speech, syntax
trees, the position of a piece on a game board, whether a statement is true. Control
tasks, the shuffled-label idea used here, are due to Hewitt and Liang (2019), who called
the gap between the real probe and the control its selectivity. Current practice treats a
probe as the first step: it proposes a direction, and an intervention along that direction
tests whether the model relies on it. A sparse autoencoder
(`machine-learning/sparse-autoencoder`) looks for such directions without being told
which property to look for.
