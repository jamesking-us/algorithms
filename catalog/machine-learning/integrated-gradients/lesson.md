## The idea

A model has produced an output from several input features, and you want to say how much of it
each feature is responsible for. The first tool that comes to mind is the **gradient**: how much
the output would change for a tiny change in each feature. Multiplied by the feature's value it
gives **gradient times input**, a quick attribution that needs one backward pass.

It fails where the model has stopped responding. A sigmoid that is already near 1 is flat: the
gradient is almost zero, though the features are what pushed it there. **Integrated gradients**
looks at the whole way instead of only the end. Choose a **baseline** input that stands for "no
information", draw the straight line from the baseline to the real input, and add up the
gradient along it. Feature i is credited with

    (x_i − baseline_i) × the average of ∂f/∂x_i along the line.

The integral is approximated by a sum over m points. This topic uses the midpoint rule: the
gradient at the middle of each of m equal pieces, α = 0.5/m, 1.5/m, ..., (m − 0.5)/m of the way.

On screen the **features** table holds the input, the gradient at the input, gradient times
input and, for each baseline, the baseline's values, the integrated gradients and the exact
Shapley values against the same baseline, for comparison. The **along the path** chart shows the
model's output at each point of the line, rising from f(baseline) to f(input). The
**attribution from** chart shows each feature's credit building up as the steps are added.

**What is real and what is a stand-in.** The integrated gradients, the gradients and the Shapley
values are computed exactly as described. The model is a stand-in: a short formula, a sigmoid or
the identity of a sum of products, whose gradient is written out by hand where a real network
would use backpropagation. The feature names are decoration.

## Why it works

Along any path, the change in the output is the integral of the gradient along it: the
fundamental theorem of calculus, one coordinate at a time. Splitting that integral by
coordinate gives each feature its share, and the shares add up to f(input) − f(baseline) exactly.
This is **completeness**. Gradient times input has no such guarantee: it multiplies a slope taken
at one point by a whole distance.

**A saturated model: the gradient at the input is flat, the features still matter.** The model
is sigmoid(2a + 2b + c − 3) at the input (3, 3, 1), which is 0.99995. The gradient there is about
0.00009, so gradient times input gives all three features almost nothing; the table marks them.
The path chart shows the output climbing from 0.047 at the zero baseline to 1 in the first half
of the line, and the integrated gradients give a and b 0.44 each and c 0.07, adding up to the
rise of 0.95. The Shapley values agree on the order, a and b 0.46, c 0.03.

**Three steps: the sum misses the total, completeness shows it.** The same model with m = 3.
The three midpoints miss most of the steep part of the curve, and the credits add up to 1.040
instead of 0.953. Completeness is the check: when the sum is off, the steps are too few. The
note says by how much.

**Two baselines, two different answers.** The model is sigmoid(rooms − 0.5·age + rooms·garden − 2)
at rooms 3, age 2, garden 1. From all zeros, age gets −0.17: it is 2 away from a baseline of 0.
From an average house (2 rooms, age 2, half a garden) age gets exactly 0, because it equals the
baseline, and the total to share is 0.45 instead of 0.83. Both answers are correct for their
question; "compared with what?" is part of every attribution.

**A product of two features: gradient times input counts it twice.** The model is
10 + 3·rooms − 0.5·age + 2·rooms·garden, with no sigmoid. Gradient times input gives rooms 20 and
garden 8, adding to 25 where the output rose by 17 from the zero baseline: the joint term,
2·4·1 = 8, has been given in full to both features. Integrated gradients splits it, rooms 16 and
garden 4, and here equals the Shapley values exactly.

## Cost

| Measure | Cost |
|---|---|
| Gradient times input | one gradient |
| Integrated gradients with m steps | m gradients, each one forward and one backward pass |
| Exact Shapley values for n features | 2ⁿ model evaluations |

With a network, m gradients cost m backward passes, typically 20 to 300, and can be run as one
batch. That is far cheaper than Shapley values for many features, and the price of completeness
is the choice of m.

## Pitfalls

- **The baseline is part of the answer.** See the third input. A black image, a blurred image,
  a zero embedding and an average input are all in use and give different attributions.
- **Too few steps break completeness silently** unless you check the sum, as the second input
  does. Check it every time.
- **The straight line is a choice.** Other paths from the baseline to the input also satisfy
  completeness and can give different shares when features interact. Integrated gradients is the
  one that treats the features symmetrically along the diagonal; it coincides with Shapley values
  in some models, as in the fourth input, but not in general, as in the first.
- **Points on the path may be inputs the model never saw.** Half of a real image and half of
  black is not a natural image, and the model's gradient there may mean little.
- **A stand-in model.** A formula with three features. A real use runs backpropagation through a
  network with thousands of input features, and the result is usually shown as a map over them.

## In practice

Integrated gradients was introduced by Sundararajan, Taly and Yan (2017), who derived it from
two axioms: sensitivity (a feature that changes the output gets credit) and implementation
invariance (two networks computing the same function get the same attributions). It is built
into the common interpretability libraries for deep learning and is used to explain image
classifiers, text models and models of tabular data. Variants average over several baselines
or over noisy copies of the input. The topic on Shapley values shows the averaging over orders
that this topic compares against; the topics on adversarial examples and on activation patching
show other uses of a model's gradient and internals.
