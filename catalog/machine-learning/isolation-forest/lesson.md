## The idea

An **isolation forest** finds anomalies without modelling what normal data looks like. It
cuts the data at random until every point stands alone, and notices which points were cut
off soonest. A tree is grown like this:

1. Pick a coordinate at random (here x or y).
2. Pick a cut at random between the smallest and largest value of that coordinate among the
   points in the current box.
3. Split the points into the two sides of the cut and repeat in each side, until a side holds
   one point (or identical points, or the depth limit is reached).

The **path length** of a point is the number of cuts above its leaf. A leaf that still holds
s points (identical ones, or at the depth limit) adds c(s), the average path length an
unfinished search would still need, where for n points

    c(n) = 2 (ln(n − 1) + 0.5772…) − 2 (n − 1) / n

Several trees are grown, each point's path lengths are averaged to E[h], and the **anomaly
score** is 2^(−E[h] / c(n)). It is near 1 when a point is isolated much sooner than average,
about 0.5 for a typical point, and lower for points deep inside dense regions. Points above the
threshold (0.6 here) are marked **anomalies**.

On screen each cut is drawn as a segment across the box it splits, so the plane fills with a
growing partition, and a point lights up when it reaches its leaf. Its path length goes into
that tree's column of the **path lengths** table. When the next tree starts the cuts are
cleared. After the last tree come the mean and score columns, and the flagged points.

## Why it works

A random cut lands between two points with probability proportional to the gap between them.
A point far from the rest sits behind a wide gap, so one of the first cuts is likely to fall
in it and separate the point. A point in a dense cluster is surrounded by narrow gaps and
needs many cuts. Dividing by c(n), which is the expected depth of a random point in a random
binary search tree of n points, makes scores comparable between data sets of different sizes.

**Two points far from a cluster: isolated in a cut or two.** Eleven points form a cluster
near (4, 4.5); L at (8.8, 8.6) and M at (8.9, 1.2) are far off. Across three trees L needs 2,
3 and 1 cuts and M needs 1, 2 and 2, while points in the cluster need 3 to 8. With c(13) =
4.28, L and M score 0.72 and 0.76 and are flagged; every other point stays below 0.5.

**A point between two clusters: one cut through the gap isolates it.** Two clusters of six
sit at the upper left and lower right, and M sits alone at (5, 5) between them. Most cuts in
either coordinate fall in the wide empty middle, and M ends up alone after 3, 2 and 2 cuts,
scoring 0.69. The cluster points need 3 to 5. Two cluster points, E and F, are at exactly the
same place: no cut can separate them, so their leaf adds c(2) = 0.15 to the depth, giving path
lengths like 5.15.

**A point in the hole of a ring: the blind spot of straight cuts.** Eight points form a ring
and I sits at its centre, far from all of them. A human calls I the anomaly, but axis-parallel
cuts cannot cut I off without first cutting the ring apart: any cut that passes near I also
passes between ring points. I gets the lowest score of all (0.43), while G, at the bottom of
the ring, happens to be cut off early in three of four trees and is flagged at 0.64. Isolation
forests detect points that are *few and far along the coordinates*, not points in holes.

## Cost

| Step | Cost |
|---|---|
| One tree on a sample of ψ points | O(ψ log ψ) expected |
| t trees | O(t ψ log ψ) |
| Scoring one point | O(t log ψ) |
| Memory | O(t ψ) |

Trees do not need to be grown to the end: only short paths matter, so the depth is usually
capped at about log₂ ψ, and the remaining depth is estimated with c(size). Each tree is
usually grown on a small random sample (ψ = 256 in the original paper) rather than on all the
data, which keeps the cost independent of the data size.

## Pitfalls

- **Few trees are noisy.** With three or four trees, as here, one unlucky tree moves a score a
  lot (G in the third input). In practice 100 or more trees are averaged.
- **Holes and non-axis structure.** As the ring shows, a point in a gap surrounded by data on
  all sides is hard to isolate. The extended isolation forest cuts along random directions
  instead of coordinates, which helps with this.
- **Clusters of anomalies.** A tight group of anomalies shields its members from each other
  (masking): it takes many cuts to separate them. Sub-sampling helps, as a small sample is
  less likely to contain the whole group.
- **The threshold is a choice.** Scores rank points; deciding how many to call anomalies
  needs an expected contamination rate or a look at the score distribution.

## In practice

Liu, Ting and Zhou introduced the isolation forest in 2008. It is one of the most used
unsupervised anomaly detectors because it is fast, needs no distance computations and scales
to large data: scikit-learn's `IsolationForest`, Spark and many monitoring products provide
it. Typical uses are fraud detection on card transactions, intrusion detection on network
logs, and spotting faulty sensors or unusual machine behaviour in industrial data.
