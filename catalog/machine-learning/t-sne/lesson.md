## The idea

**t-SNE** (t-distributed stochastic neighbour embedding) draws high-dimensional points on a
plane so that points that were near neighbours stay near neighbours. It does not try to
keep distances: it keeps *who is close to whom*.

It works in two stages.

1. **Affinities in the original space.** For each point i, put a bell curve on it and turn
   the squared distances to the others into probabilities p_j|i ∝ exp(−β_i · d²_ij): how
   likely i would be to pick j as its neighbour. The width of each bell is chosen by
   bisection so that every point has the same **perplexity**, roughly its number of
   effective neighbours: a point in a dense region gets a narrow bell, one in a sparse
   region a wide one. The two directions are then averaged into symmetric affinities
   p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs.
2. **A layout that matches them.** The points start at random near the origin of the plane.
   There the affinity of a pair is measured with a heavy-tailed curve,
   q_ij ∝ 1 / (1 + distance²), the Student t curve with one degree of freedom. Gradient
   descent with **momentum** moves the points to reduce the **KL divergence**
   Σ p_ij · log(p_ij / q_ij): pairs with p > q attract and pairs with p < q repel.

For the first **early** iterations every p is multiplied by the **exaggeration**: the
attractions are stronger than they should be, so the clusters pull themselves together
before they settle among each other.

On screen the **affinity** table shows every p_ij for the **data**, with the point
**names** on both sides. The **layout** plane shows the points, coloured by the **groups**
from the input; the colours are only for reading the picture, t-SNE never sees them. Every
**every** iterations the points are redrawn and the **divergence** chart adds the current
KL divergence; a note marks the end of early exaggeration.

## Why it works

KL(P ‖ Q) punishes a pair heavily when p is large and q small, so true neighbours must be
close on the plane. It hardly punishes the opposite, so the layout is free to put
non-neighbours anywhere far away. The heavy tail of 1 / (1 + d²) is the "t" in the name: a
moderate distance in the original space can be represented by a much larger distance on the
plane, which gives clusters room to separate. With a Gaussian here as well (plain SNE),
everything crowds into the middle.

The data are nine points in four dimensions, three tight groups a, b and c.

**Three clusters in four dimensions, perplexity 3** gives each point about three effective
neighbours, its own group: 89% of the total affinity lies within the groups (p for a1–a2 is
0.041, for a1–b1 only 0.0032). The points start within about 0.1 of the origin. During early
exaggeration the divergence falls from 0.63 at iteration 10 to 0.30 and stalls while the
groups gather; when the exaggeration ends at iteration 40 the groups push each other apart
and the divergence drops to 0.049 by iteration 50 and 0.011 by 150. The three groups end in
three tight spots about 4 to 8 units apart.

**Perplexity 1.5: each point keeps one neighbour, clusters fly apart** narrows every bell
so far that all of the affinity, to three decimals, lies inside the groups, and almost none
between them. Nothing holds the groups together, so they repel each other further than
before: the layout is about 10 units across instead of 8. Within a group, each point now has
essentially one neighbour, so the group itself is looser: b2 sits 1.2 away from b1. The
divergence ends at 0.096, higher than before, because a heavy-tailed q cannot be as peaked
as these p.

**Perplexity 7: everyone is a neighbour, the layout stays small** widens the bells until
each point sees seven of its eight companions as neighbours. The affinities are almost
uniform: every one lies between 0.0067 and 0.028, and only 47% of the total lies within the groups
(25% would be perfectly uniform). The layout that matches nearly equal affinities is one
where all points are nearly equally far apart, so it stays within about 1 unit of the
origin, with the three groups only just distinguishable. The divergence is 0.001: an almost
perfect match to an almost uninformative P.

## Cost

| Measure | Cost |
|---|---|
| Affinities | O(n² · d) for the distances, plus O(n² · b) for b bisection steps |
| One iteration of gradient descent | O(n²): every pair attracts or repels |
| Memory | O(n²) for P |

Barnes-Hut t-SNE cuts an iteration to O(n log n) by treating distant groups of points as
one, and sparse approximations of P keep only each point's nearest neighbours.

## Pitfalls

- **Distances between clusters mean little.** How far apart the groups end depends on the
  perplexity, the exaggeration and the number of iterations, as the three inputs show with
  the same data. So does the size of each cluster on the plane.
- **Perplexity matters.** It must be smaller than the number of points; typical values are
  5 to 50. Too small fragments real clusters, too large blurs them. Try several.
- **Underflow in the calibration.** When the bell must be very narrow, exp(−β · d²) can
  underflow to 0 for every neighbour, and the row of probabilities is lost. The code measures
  each distance from the nearest neighbour's, which changes no probability but keeps the
  largest term at exactly 1. A point with several equally near neighbours cannot get a
  perplexity below their number however narrow the bell.
- **The divergence is not comparable across perplexities.** The lowest divergence here
  belongs to the least informative layout.
- **Random and not unique.** The start comes from the seeded generator; another **seed**
  can give a rotated, mirrored or rearranged layout. Different runs are not directly
  comparable.
- **Not a mapping.** t-SNE places the given points; it gives no function to place a new
  point, unlike PCA.
- **The axes have no meaning.** Only the neighbourhoods do, and the plane's scale is chosen
  per input here so that each layout fills the picture.

## In practice

Van der Maaten and Hinton published t-SNE in 2008, and it quickly became the standard way to
look at high-dimensional data: single-cell gene expression, the hidden layers of neural
networks, word embeddings and image features. Implementations in scikit-learn, openTSNE and
FIt-SNE use Barnes-Hut or interpolation to handle hundreds of thousands of points, with
early exaggeration of about 12 for the first 250 iterations. UMAP (2018) makes a similar
picture faster and keeps more of the global structure, and has displaced t-SNE in many
fields; both are for looking at data, not for clustering or measuring it.
