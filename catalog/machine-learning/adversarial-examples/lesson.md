## The idea

An **adversarial example** is an input that has been changed slightly, on purpose, so
that a classifier which got it right now gets it wrong. The change is not random. It is
aimed, using the classifier's own gradient.

Training uses the slope of the loss with respect to the weights, to change the weights so
that the loss falls. The same backward pass, carried one step further, gives the slope of
the loss with respect to the **input**. Moving the input up that slope makes the loss
rise. The **fast gradient sign method** takes the crudest such move: change every
coordinate of the input by the same small amount ε, upwards where the slope is positive
and downwards where it is negative.

x′ = x + ε · sign(∂loss/∂x)

This topic first trains a small classifier on generated points, by gradient descent (the
**loss** chart). It then picks one point the classifier gets right and tries the step
with growing ε until the answer flips. The **attack** table lists each try: the step
size, the probability the classifier still gives to the true class, and whether the
answer has flipped. Then random steps of the same size, every coordinate moved by ε up or
down by coin flip, are tried for comparison.

With two inputs the **points** plane shows the training points (diamonds are class 1,
dots class 0), shaded by the classifier's probability of class 1, the point attacked, the
gradient-sign step and each random step. With twenty inputs there is no picture: the
input is drawn as twenty bars, in hundredths, and the **score** chart follows the
classifier's score as the inputs are changed one at a time.

Everything shown is computed here: the classifiers are really trained and the steps are
really taken. What is small is the scale. The well-known examples are images, with
hundreds of thousands of inputs, changed by amounts too small to see.

## Why it works

For logistic regression (`machine-learning/logistic-regression`) the score is w · x + b.
Moving every coordinate by ε against the sign of its weight changes the score by exactly
ε times the sum of the |wᵢ|. Every coordinate pushes the same way, so nothing cancels. A
random step changes the score by a sum of the same terms with random signs, which mostly
cancel: its typical size is ε times the square root of the sum of the wᵢ². The more
inputs there are, the larger the gap between the two.

**A point near the boundary: a tiny step flips it.** The point attacked is the correctly
classified point nearest the boundary, given 56%. A step of 0.02 leaves it at 51%; a
step of 0.05 takes it to 44% and across the line.

**A confident point under a small network: a larger step is needed.** The classes are
the inside and outside of a circle, and the classifier is a network with one hidden layer
of six units (`machine-learning/multilayer-perceptron`), so the boundary is curved. The
point attacked is the one the network is surest of. Steps up to 0.3 leave it at 100%,
0.4 at 83%, and 0.5 flips it. The sign of the gradient is taken once, at the starting
point; for a curved boundary it is a good direction, not the best one.

**Random steps of the same size, in two dimensions.** A point given 99% needs a step of
0.6. Of eight random steps of that size, two flip the answer and six do not. With two
coordinates there are only four ways to choose the signs, so one random step in four is
the gradient-sign step itself. In two dimensions aiming gains little.

**Twenty inputs: small changes add up, and random steps do not flip it.** Logistic
regression on twenty inputs. The point has a score of −4.4 and is given 99%. The weights'
absolute values sum to 17.9, so moving each input by 0.3 shifts the score by 5.4 and the
answer flips; the score chart climbs with every input changed. A random step of 0.3 per
input shifts the score by about 1.4 either way, and none of 200 does it. Counting every
one of the 1,048,576 sign patterns, 409 flip the answer: 0.04%.

## Cost

| Measure | Cost |
|---|---|
| One gradient-sign step | one forward and one backward pass |
| Trying s step sizes and r random steps | s + r forward passes more |
| Training the classifier here: e epochs, n points, d inputs, h hidden units | O(e · n · d · h) |

The attack costs about as much as one step of training on one example, which is why it
is practical against large models and why it can be used inside training.

## Pitfalls

- **"Small" needs a yardstick.** In the last input each coordinate moves by 0.3, and the
  two class centres are 0.5 apart in every coordinate with a spread of 1.0. That is a
  third of the natural variation of each input, not an invisible change. The toy shows
  the arithmetic by which twenty small pushes add up to a large one. The striking
  version, where the change cannot be seen, needs the number of inputs an image has, so
  that the same total is reached with a far smaller ε.
- **In two dimensions the attack looks unremarkable.** The first three inputs show the
  mechanics. They do not show a gap between aimed and random steps, because in two
  dimensions there is none to speak of.
- **One step is the weakest attack.** Taking many small steps and recomputing the
  gradient each time finds flips that a single step misses. A defence tested only
  against the single step is untested.
- **A flipped label is not a fooled human.** Here a point moved by 0.5 may simply be a
  point of the other class. The definition of an adversarial example assumes the change
  leaves the true label alone, which is plausible for an image and not for these points.
- **The attacker here sees the gradient.** That is the easy case. Attacks without it
  exist, by estimating the gradient from queries or by attacking a similar model and
  transferring the result.

## In practice

Adversarial examples for neural networks were reported by Szegedy and colleagues (2013);
Goodfellow, Shlens and Szegedy (2014) introduced the fast gradient sign method and the
explanation used here, that models which are close to linear in a high-dimensional input
must be sensitive to many small aligned changes. The standard defence is adversarial
training: generate such examples during training, usually with a multi-step attack
(Madry and colleagues, 2017), and train on them. It costs several times the computation
and some accuracy on clean inputs, and it protects only against the kind of change it
was trained on. The gradient with respect to the input has other uses: it is the basis of
saliency maps, and of generating inputs that maximise a chosen output.
