## The idea

A **decision tree** classifies a point by asking a chain of yes-or-no questions, each about
one coordinate: "is x below 4?". A yes sends the point to the left child, a no to the right,
and so on down to a **leaf**, which names a class. Training means choosing the questions,
and it is done from the top down:

1. Take the points that reach this node. If they are all of one class, or the depth limit is
   reached, make a leaf that predicts the most common class.
2. Otherwise try a threshold halfway between every two neighbouring values, on each axis in
   turn, and score each by how mixed its two sides would be.
3. Keep the threshold with the lowest score, and repeat from step 1 on each side.

"Mixed" is measured by **Gini impurity**: one minus the sum of the squared class shares. It
is the chance that two points picked at random from the node are of different classes: 0 for
a single class, 0.5 for an even mix of two. A split's score is the impurity of its two sides,
each weighted by how many points it holds.

On screen the points are coloured by class. The orange outline is the **region** of the node
being built. A line sweeps across it, one candidate threshold at a time, with its score in
Variables as `impurity`; a second line stays on the best seen so far. The winner becomes a
permanent line on the plane and a node in the tree, labelled with its test. A leaf is
labelled with the number of its group and noted with how many of its points the prediction
gets right, such as "9 of 10". At the end a diamond marked **query** is dropped on the plane,
walks down the tree one test at a time, and takes the colour of the leaf it reaches.

## Why it works

Every test cuts a rectangle in two along an axis, so each node owns a rectangle and the
leaves tile the plane. The finished tree is nothing more than that tiling with one class per
tile, which is why the lines on the plane and the tree beside it say the same thing.

Splitting cannot make the training data look worse: the weighted impurity of two sides is
never above the impurity of the whole. In **Three groups, two questions** the root goes from
an impurity of 0.66 to 0.31 with `x < 4`, which cuts one group off cleanly, and `y < 5`
takes the rest to 0. As long as no two points of different classes share a position, an
unlimited tree reaches zero training errors.

The search is **greedy**: it takes the best single split now and never reconsiders. In
**A checkerboard: no single split is enough** each class occupies two opposite corners, so
no line can separate them. The best first split, `x < 5`, only lowers the impurity from 0.5
to 0.42. It is still worth making, because `y < 5.5` then cleans up both halves completely.
The gain of a split can lie entirely in what it makes possible one level down.

Zero training errors is not the goal, though. The two noisy inputs use the same twenty
points: group 1 on the left, group 2 on the right, and one stray point of the wrong colour
on each side. In **Noisy data, one split allowed: two mistakes left alone** the tree asks
`x < 5`, both leaves read "9 of 10", and the query at (2.3, 4.6), deep in group 1's half, is
called group 1. In **Noisy data, no limit: the tree memorises the noise** nine splits fence
each stray point into a box of its own and `training errors` falls to 0, but the same query
now lands in the stray point's box and is called group 2. The deeper tree is better on the
points it has seen and worse on the one it has not: that is **overfitting**.

## Cost

| Measure | Cost |
|---|---|
| Choosing one split, as written here | O(d · n²): d axes, up to n − 1 thresholds, n points counted for each |
| Choosing one split, sorted | O(d · n log n): sort once per axis, then update the counts as the threshold moves |
| Whole tree | about log n levels when splits are balanced, up to n − 1 splits when they are not |
| One prediction | one comparison per level |
| Memory | O(n): at most n leaves |

n is the number of points at the node and d the number of features (2 here).

## Pitfalls

- **An unlimited tree memorises its data.** Limit the depth, require a minimum number of
  points per leaf, or grow fully and prune back using data held out from training.
- **Greedy can be fooled.** If the four corners of the checkerboard held equal numbers, every
  cut through the middle would score exactly 0.5, no better than not splitting, and the
  search would shave thin pure strips off the edges instead. The input here has corners of
  7, 3, 3 and 7 points so that the central cut wins narrowly. A rule that refuses splits
  with no gain would stop at the root; this implementation splits even with zero gain.
- **Only axis-aligned cuts.** A diagonal boundary has to be approximated by a staircase of
  many small splits.
- **Unstable.** Moving a few points can change the first split, and with it everything below.
- **Ties need a rule.** Of equally good splits the first one tried wins here: x before y,
  low thresholds first. Of equally common classes in a leaf the lowest-numbered wins.
  Without fixed rules two implementations grow different trees.
- **The boundary case.** The test is `<`, so a point exactly on a threshold goes right.

## In practice

Trees need no feature scaling, handle numbers and categories alike, and can be read by a
person, which keeps them in use for credit, medical and policy rules. The classic algorithms
are **CART** (Gini impurity, binary splits, as here) and **ID3/C4.5** (entropy). A single
tree is rarely the most accurate model because of its instability, so trees are mostly used
in crowds: a **random forest** averages many trees grown on resampled data, and **gradient
boosting** (XGBoost, LightGBM) adds small trees one after another, each correcting the last.
Those libraries bucket each feature into a histogram so that choosing a split costs a pass
over the buckets rather than over the points. For predicting a number instead of a class the
same procedure applies with variance in place of impurity.
