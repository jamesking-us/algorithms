## The idea

**Spectral clustering** splits data by how points are connected rather than by where they
are. It works in three steps:

1. Build a **similarity graph**: join every point to its k nearest neighbours (an edge if
   either point picks the other).
2. Form the **graph Laplacian** L = D − W, with each node's degree on the diagonal and −1 for
   every edge. For any labelling x of the nodes, x · L x is the sum of (x_i − x_j)² over the
   edges: how much the labelling changes along edges.
3. Find the **Fiedler vector**, the unit vector at right angles to the constant vector
   (1, 1, …, 1) that makes x · L x smallest. It is the eigenvector of the second smallest
   eigenvalue of L. Split the points by its sign.

Here the Fiedler vector is found by **power iteration**. Repeatedly multiplying a vector by a
matrix makes it turn towards the eigenvector with the largest eigenvalue. Multiplying by
c I − L, where c is at least the largest eigenvalue of L (twice the largest degree is enough),
turns the smallest eigenvalues of L into the largest. The constant vector is L's eigenvector
for 0, so after every multiplication its direction is taken out (subtract the mean) and the
vector is scaled back to length 1. What remains converges to the Fiedler vector.

On screen the points are the nodes of the graph, at their positions in the plane. Each node
shows its entry of the current vector. The first few multiplications are shown one by one,
then one in 25, and the last one, when the vector has stopped changing. The chart follows
v · L v, which falls towards the second eigenvalue. At the end the nodes are coloured by sign
(**Cluster 1** for v ≥ 0, **Cluster 2** for v < 0) and the edges between the clusters are
marked **Cut**.

## Why it works

v · L v adds up the squared jumps of v along edges. A unit vector that has to have mean 0
(it is at right angles to the constant vector) cannot be constant, so it must be positive
somewhere and negative elsewhere. The cheapest way to arrange that is to be nearly constant
inside well-connected parts of the graph and to change across the few edges between them.
The signs of the Fiedler vector therefore approximate the smallest balanced cut of the graph
(a relaxation of the normalised-cut problem, which is NP-hard when solved exactly).

**Two rings: no straight line separates them.** A ring of 6 points sits inside a ring of
12. Any method that assigns points to the nearest centre, such as k-means, draws a straight
boundary and cuts both rings in half. With k = 2 each point is joined only to its neighbours
on its own ring, so the graph has two components. The Fiedler vector is then constant on each:
after 85 multiplications every inner node is 0.333 and the outer ones are around −0.16, v · L v
is down to 0.001, and no edge is cut.

**Two interlocking moons.** Two arcs of 12 points each curl into each other; again the
nearest-neighbour graph keeps them apart. Power iteration converges slowly here (each moon is
a long chain, so the next eigenvalue is also small): after 111 multiplications the second
moon's values still run from −0.01 to −0.35. The signs are already right, though, and the
split matches the moons exactly. Signs settle long before the values do.

**Two groups joined through one point: the cut crosses one edge.** Two blobs of seven points
are linked through a single point H at the origin (k = 3), so the graph is connected and the
second eigenvalue is not 0: v · L v levels off at 0.163. The Fiedler vector is near 0.27 on
the left blob, near −0.28 on the right and 0.07 on H. H joins the left group, and exactly one
edge, H to I, is cut: the bottleneck of the graph.

## Cost

| Step | Cost |
|---|---|
| k-nearest-neighbour graph, naively | O(n² log n) |
| One multiplication by c I − L | O(n + edges) |
| Power iteration to tolerance | O((n + edges) · iterations) |
| Dense eigendecomposition instead | O(n³) |

The number of iterations depends on the gap between the second and third eigenvalues: the
smaller the gap, the slower the convergence, as the moons show. Library solvers use Lanczos
or LOBPCG, which converge much faster than plain power iteration.

## Pitfalls

- **The graph decides everything.** Too small a k breaks a cluster into pieces; too large a k
  links the clusters. With Gaussian similarities the width plays the same role.
- **Slow convergence.** When two eigenvalues are close, power iteration takes many steps, and
  stopping early gives a vector that is a mixture of eigenvectors.
- **More than two clusters.** One sign split gives two groups. For k clusters, take the first
  k eigenvectors as new coordinates for every point and run k-means on them, or split
  recursively.
- **Unbalanced sizes.** The plain Laplacian favours cutting off small groups; the normalised
  Laplacians (dividing by degree) balance the cut by volume.

## In practice

Fiedler studied the second eigenvalue of the Laplacian, the "algebraic connectivity", in
1973. Shi and Malik's normalised cuts (2000) brought spectral partitioning to image
segmentation, and Ng, Jordan and Weiss (2001) gave the k-means-on-eigenvectors recipe used
today. scikit-learn's `SpectralClustering`, graph partitioners for parallel computing,
community detection in networks and Google's PageRank all rest on eigenvectors of graph
matrices found by power-iteration-like methods.
