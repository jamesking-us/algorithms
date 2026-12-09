## The idea

**DBSCAN** (density-based spatial clustering of applications with noise) groups points by
how crowded their surroundings are. It needs two numbers: a radius **eps** and a count
**min_points**. Every point then falls into one of three kinds:

- a **core point** has at least min_points points within eps of it, itself included;
- a **border point** is not a core point but lies within eps of one;
- **noise** is everything else.

A cluster is a set of core points that can be reached from one another in steps of at most
eps, together with the border points around them. The algorithm finds the clusters one at a
time:

1. Take the next point that has not been looked at and count the points within eps. If
   there are too few, set it aside as noise for now.
2. Otherwise it is a core point and starts a new cluster. Its neighbours join the cluster
   and go into a queue.
3. Take points from the queue one by one and count around each. If it is a core point too,
   its neighbours that are not yet in a cluster join and are queued as well. A point that
   was set aside as noise joins as a border point and is not examined again.
4. When the queue is empty the cluster is complete. Go back to step 1.

On screen a circle of radius eps is drawn round the point being examined and `neighbours`
in Variables shows how many points are inside it. If that is enough, the circle stays and
the point takes its cluster's colour; so at the end every core point has a circle round it
and every border point is coloured but bare. Points waiting in the queue `to visit` are
shown as discovered. A point set aside as noise turns grey ("ruled out"). The last three
variables count the core, border and noise points.

## Why it works

Being within eps of each other links two core points, and chains of such links divide the
core points into connected groups. Steps 2 and 3 are a breadth-first search along those
links: starting from one core point, the queue reaches every core point of its group and no
other, since crossing to another group would need a link that does not exist. So the core
points of each cluster, and the number of clusters, do not depend on the order in which the
points are visited. Nor does noise: a point is noise exactly when no core point is within
eps of it.

Nothing in this asks for a cluster to have a centre or a particular shape, only that it is
connected by dense steps.

- In **Two blobs, their fringes and three stray points** the first point examined has too
  few neighbours and turns grey. Later a core point of the first blob finds it inside its
  circle, and it takes that blob's colour: it was a border point all along. The run ends
  with two clusters, 15 core points, 4 border points on the fringes and 3 points of noise
  that no circle ever reaches.
- In **A ring around a blob: two clusters no centroid could separate** one search walks
  right round the ring, each point handing on to the next, and a second fills the blob in
  the middle. The ring and the blob have the same centre, so no method that assigns points
  to the nearest of two centres could tell them apart. The gap between them is wider than
  eps, and that is all DBSCAN needs.
- **A radius too small: everything is noise** uses the points of the first input with eps
  reduced from 1.2 to 0.4. No circle holds four points, there are no core points, and all
  22 points are ruled out. The result depends on the scale you tell it to look at.

Distances are compared as squares, dx² + dy² ≤ eps², so no square root is taken.

## Cost

| Measure | Cost |
|---|---|
| Counts around a point | n: each point is examined exactly once |
| One count, as written here | O(n): the distance to every point |
| Total, as written here | O(n²) |
| Total with a spatial index | about O(n log n) in few dimensions |
| Memory | O(n) for the labels and the queue |

A grid with cells of side eps, or a k-d tree, answers "which points are within eps?" without
looking at every point. In many dimensions such indexes stop helping and the cost returns
to O(n²).

## Pitfalls

- **Choosing eps.** Too small and everything is noise; too large and separate clusters
  merge into one. A common guide: for every point find the distance to its k-th nearest
  neighbour, sort these distances, and put eps where the sorted curve bends sharply upward.
- **One density for the whole data set.** A single eps cannot fit a tight cluster and a
  loose one at once: either the loose one dissolves into noise or the tight one swallows
  its surroundings. OPTICS and HDBSCAN were designed for this.
- **Border points depend on the order.** A border point within eps of core points of two
  clusters joins whichever cluster reaches it first. Core points and noise do not change.
- **Does the count include the point itself?** Here it does, as in the original paper.
  Implementations that do not need min_points one lower for the same result.
- **Bridges.** A thin line of points between two clusters, if dense enough, joins them.
- **Scale and dimension.** One radius is applied to all coordinates, so they must be on
  comparable scales, and in many dimensions distances become too alike for any radius to
  separate dense from sparse.

## In practice

DBSCAN is used where the number of clusters is not known in advance, where clusters are
not round, and where some points belong to no cluster at all: grouping GPS fixes into
visited places, finding regions of activity on a map, separating objects in a laser scan,
and flagging the noise points as anomalies. Unlike k-means it has no random start, so the
same data and order give the same answer. Libraries run it on a spatial index, and
**HDBSCAN**, which in effect tries every eps and keeps the clusters that persist, is the
usual choice when densities vary.
