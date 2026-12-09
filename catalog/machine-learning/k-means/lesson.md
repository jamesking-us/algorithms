## The idea

**Clustering** means splitting points into groups so that points in the same group are close
together, without being told what the groups are. k-means does it with k movable markers
called **centroids**, one per group, and repeats two steps:

1. **Assignment.** Every point joins the group of the centroid nearest to it.
2. **Update.** Every centroid moves to the **mean** (the average position) of the points in
   its group.

When a round passes in which no point changes group, the centroids have nowhere left to go
and the algorithm stops. This two-step loop is also known as **Lloyd's algorithm**.

On screen the white balls are the data. The diamonds are the centroids, each in the colour
of its group; they start on top of k data points chosen at random. In the assignment step a
line joins a point to each centroid in turn as the distance is measured, and the point takes
the colour of the nearest one. In the update step each diamond slides to the middle of its
colour. The chart shows the **error** after each round's assignments: the sum, over all
points, of the squared distance to the point's own centroid. Variables shows how many points
changed group in the round.

## Why it works

The error is the quantity k-means is trying to make small, and **neither step can raise it**:

- Assignment moves a point only to a centroid that is at least as near, so that point's
  share of the error cannot grow.
- Update puts each centroid at the mean of its group, and the mean is exactly the position
  that makes the sum of squared distances to a set of points as small as possible.

There are only finitely many ways to split n points into k groups, and the error falls every
time a centroid moves, so no grouping can come back and the loop cannot run for ever. It ends
at a **fixed point**: every point is with its nearest centroid and every centroid is at the
mean of its points.

A fixed point is not the same as the best answer. In **Three blobs, three centroids** two
centroids start in the lower right blob and none on the left, yet one of them is pulled
across and the error falls from 184 to 23. **A bad start: two centroids share one blob**
uses the same points and a different random start, with two centroids in the left blob. They
divide that blob between them, the third centroid settles between the two blobs on the
right, and the run stops with an error of 89: nearly four times worse, and stable. No single
point gains by changing group, so nothing moves.

## Cost

| Measure | Cost |
|---|---|
| One round | n · k distances for the assignment, then O(n) for the means |
| Rounds | usually a handful; in rare worst cases exponentially many |
| Memory | O(n + k) |

In practice the number of rounds grows slowly with n, and implementations stop early once
the error improves by less than a tolerance.

## Pitfalls

- **The start decides the answer.** Run it several times from different starts and keep the
  result with the lowest error, or spread the starting centroids out (k-means++).
- **k is your choice, and the error cannot make it for you.** More centroids always lower
  the error: **k = 5: more centroids than blobs** ends at 14, below the 23 of the correct
  three, by cutting the left blob into three. **k = 2: two blobs have to share** ends at 93.
  A common guide is to plot the final error against k and look for the bend where adding
  centroids stops helping much.
- **It expects round blobs of similar size.** Long, curved or very unequal clusters are cut
  in the wrong places, because all that matters is distance to a centre.
- **Scale matters.** A coordinate measured in large numbers dominates the distance. Put the
  features on comparable scales first.
- **Outliers pull centroids.** Distances are squared, so one far point moves a mean a lot.
- **Empty groups.** A centroid can end up with no points. This implementation leaves it
  where it is; libraries usually move it somewhere useful.
- **Equal distances.** A point exactly as near to two centroids joins the lower-numbered one.
  Without a fixed rule, two implementations can disagree.

## In practice

k-means is the usual first tool for clustering because it is simple and fast. It reduces an
image to a palette of k colours, groups customers or documents by their feature vectors,
and compresses data by replacing each vector with the number of its centroid (**vector
quantisation**), which is how many approximate nearest-neighbour indexes are organised.
Production versions start with k-means++, use mini-batches for very large data, and skip
distance computations that the triangle inequality shows cannot matter. When clusters are
not round blobs, **Gaussian mixtures**, **DBSCAN** or hierarchical clustering fit better.
