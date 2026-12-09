## The idea

**k-medoids** splits points into k groups, like k-means, but every group's centre must be
one of the data points: its **medoid**, the member with the smallest total distance to the
others in its group. The quality of a choice of medoids is the **total cost**: the sum, over
all points, of the distance to the nearest medoid.

The classic algorithm, **PAM** (Partitioning Around Medoids), improves the choice by
**swapping**:

1. Start with k points chosen at random as medoids. Every point joins its nearest medoid.
2. Try every swap of one medoid for one point that is not a medoid, and compute the total
   cost each swap would give.
3. If the cheapest swap lowers the cost, make it and go back to step 2. Otherwise stop.

Distance here is the **Manhattan distance**, |dx| + |dy|: the length of a route along a
street grid.

On screen the diamonds are the medoids, each in its group's colour, and every point takes
the colour of its nearest medoid. While swaps are tried, a line joins a medoid to the
candidate point that might replace it, and Variables shows the **candidate cost**, the total
cost if that swap were made. After every candidate is tried, the best swap moves a diamond
to its new point. The chart shows the total cost after each swap.

## Why it works

Every swap that is made lowers the total cost, and there are only finitely many sets of k
points, so the loop must end, at a set of medoids that no single swap can improve. In
**Three blobs, three medoids** the random start puts two medoids in the lower left blob and
one at the top; the first swap moves one of them to the right blob (cost 40 to 22), and the
second moves the other to a more central point of the lower left blob (22 to 20). Then no
swap helps.

Because medoids are actual points, k-medoids works with any measure of dissimilarity, even
one that is not a distance in space: edit distance between words, travel time between
towns, or a table of how different two customers are. Nothing has to be averaged.

## Cost

| Measure | Cost |
|---|---|
| Cost of one candidate swap | O(n · k) here, recomputing every point's nearest medoid |
| One round of PAM | k · (n − k) candidates, so O(k² · n²) here; O(k · n²) with cached nearest distances |
| Rounds | usually few |
| Memory | O(n), or O(n²) with a precomputed distance table |

## Pitfalls

- **Slow for large n.** Trying every swap is quadratic in n per round. CLARA runs PAM on
  samples, and CLARANS tries random swaps instead of all of them; FasterPAM speeds up the
  exact search.
- **A local optimum.** PAM stops when no single swap helps, even if swapping two medoids at
  once would. Its answers are usually very good, but not guaranteed to be the best.
- **k is your choice.** **k = 2: two blobs have to share** starts with both medoids in the
  lower left blob; one swap moves a medoid up to the top blob, and the cost falls from 60
  to 38. The lower right blob then shares the lower left medoid, and 38 is the best any two
  medoids can do here. As with k-means, more medoids always lower the cost, so the cost
  alone cannot choose k.
- **Ties.** A point equally near two medoids joins the lower-numbered one; equally good swaps
  keep the first found.

## In practice

k-medoids is the choice when the mean makes no sense or outliers must not pull a centre. In
**A far outlier cannot drag a medoid** the point at (9.5, 9.5) joins the top group and adds
7 to its cost, but the medoid stays on the real point (6, 8); a k-means centroid would be
pulled a fifth of the way from the group's mean towards the outlier. Medoids are also easy
to explain, since each group is represented by a real example: a typical customer, a
typical document, a representative gene. Implementations are in scikit-learn-extra, R's `cluster` package and
the `kmedoids` Python package (FasterPAM).
