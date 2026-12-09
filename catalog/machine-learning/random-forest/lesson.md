## The idea

A **random forest** is a crowd of small decision trees that vote. Each tree is grown the
ordinary way, choosing at every node the threshold that leaves the purest two sides by
**Gini impurity**, but with two sources of randomness that make the trees differ:

1. **Bootstrap sample.** A tree with n points to learn from draws n of them at random *with
   replacement*. Some points are drawn twice or more, and about a third are not drawn at all.
2. **Random feature.** At each node the split may only use one feature, drawn at random,
   instead of the best of all of them.

To classify a new point, every tree walks it down to a leaf and the forest takes the most
common answer. This is **bagging** (bootstrap aggregating) plus feature sampling.

On screen the points are coloured by class. As each tree is planted, the points it did not
draw are marked as rejected: they are **out of bag** for that tree, and Variables counts
them. The orange outline is the region of the node being built, `feature` shows the axis drawn
for it, and each split leaves a line named after its tree, such as "tree 2: y < 4.5". The
tree view grows each tree under the **vote** node; a leaf is labelled with its class and
noted with how many of its sample points agree, such as "6 of 7". When a tree is finished its
lines are cleared and the background is shaded by the share of trees so far that vote for
class 2. At the end each **query** diamond walks down every tree in turn, its votes fill a row
of the **votes** table, and the forest's answer is marked in the last column.

## Why it works

Each tree is a poor, jumpy classifier: a depth-2 tree can draw at most three cuts. But the
trees make *different* mistakes, because each saw a different sample and drew different
features, and a majority vote of many classifiers whose errors are not all the same is more
reliable than any one of them. Averaging keeps the trees' low bias and cancels much of their
variance. That only works if the trees really differ, which is the whole point of the two
random choices: without them every tree would be the same tree.

In **A diagonal boundary: five trees vote** the two classes are separated by a diagonal line,
which a single tree can only approximate by a staircase of axis-aligned cuts. The five trees
cut in different places, and the shaded vote share builds up into a finer staircase than any
one of them. The first query, at (3.5, 6.5), is called class 2 by all five trees. The second,
at (7, 4.5), is close to the boundary: the trees split 3 to 2 and the forest answers class 1.
**The same data, one tree: a staircase** grows only the first of those trees. Its shading has
just two levels, and its regions are whole rectangles.

The points a tree never saw give an honest test for free. Each point is judged only by the
trees that left it out of bag, and `out-of-bag errors` reports how often their majority is
wrong: 2 of the 17 points that were left out at least once in the diagonal forest.

**Noisy data: the majority outvotes the stray point** uses the noisy data of the decision tree
topic: group 1 on the left, group 2 on the right, and one stray point of the wrong colour on
each side. The query at (2.3, 4.6) sits right next to the stray point on the left, and an
unlimited single tree fences that stray point into a box of its own and calls the query
group 2. Here two trees get it wrong, for different reasons. The first drew y at both of its
nodes and never looked at x, so it simply calls everything below y = 5.5 group 2. The fourth
drew the stray point three times into its sample, so its leaf for x < 2.5 says group 2,
"3 of 5".
The other three trees call it group 1: the votes are 2, 1, 1, 2, 1, and the forest calls it
group 1.

## Cost

| Measure | Cost |
|---|---|
| One bootstrap sample | O(n) |
| One split, as written here | O(n²): up to n − 1 thresholds on the drawn feature, n points counted for each |
| One split, sorted | O(n log n) |
| Whole forest | T trees, each about depth levels of splits |
| One prediction | one comparison per level per tree: O(T · depth) |
| Memory | O(T · 2^depth) nodes |

n is the number of points and T the number of trees. Trees are independent of one another,
so they can be grown in parallel.

## Pitfalls

- **One random feature per split is drastic with two features.** In the noisy input, the
  first tree drew y at both levels and never looked at x, the feature that matters. Libraries
  draw a subset of about √d of d features and take the best of those; with d = 2 that is one.
- **More trees never overfit, but deeper trees can.** Adding trees only makes the vote more
  stable. The depth limit (or a minimum leaf size) still controls how closely each tree
  follows noise.
- **Out-of-bag error needs enough trees.** With one tree only about a third of the points
  are judged at all: 8 points in the one-tree input.
- **Ties need a rule.** Of equally common classes, in a leaf or in a vote, the lowest-numbered
  wins here; of equally good thresholds, the lowest. Without fixed rules two implementations
  grow different forests from the same random numbers.
- **The randomness must be reproducible.** Every draw here comes from one seeded generator
  in a fixed order: the n sample indices for a tree, then one feature per node that may split.

## In practice

Random forests, introduced by Leo Breiman in 2001, are a standard first model for tabular
data: they need little tuning, no feature scaling, cope with mixed feature types, and give
feature importances as a by-product. scikit-learn's `RandomForestClassifier` defaults to 100
fully grown trees and √d features per split. **Extremely randomised trees** go further and
draw the threshold at random too. **Gradient boosting** builds trees one after another, each
correcting the errors of the last, and usually wins on accuracy at the cost of more tuning.
