## The idea

**Principal component analysis** (PCA) looks for the direction along which a cloud of
points is most spread out. Describing each point by its position along that one direction
keeps as much of the spread as a single number can. The method has four steps:

1. **Centre.** Subtract the mean from every point, so the cloud sits around the origin.
2. **Covariance.** Compute the variance of x, the variance of y and the **covariance** of x
   and y (the sum of x · y over the centred points, divided by n − 1 as the variances are).
   They form a 2 × 2 symmetric matrix C that summarises the shape of the cloud.
3. **Power iteration.** Start from any direction v of length one. Replace v by C · v scaled
   back to length one, and repeat until v stops turning.
4. **Project.** Replace each point by the nearest position on the line through the origin
   along v.

For a direction v of length one, the variance of the data measured along v is v · (C · v).
The direction that makes this largest is the **first principal component**.

On screen the diamond is the mean. In the first step every point slides by the same amount
and the diamond lands on the origin. Variables then shows the three entries of C. The line
through the origin is the current direction; each iteration turns it, and `variance along
it` shows what the data's variance would be if measured along the line as it stands. When
the line has settled, each point slides at right angles onto it, and `share of variance
kept` reports how much of the total variance survives the projection.

## Why it works

A symmetric matrix such as C has directions it only stretches and does not turn: its
**eigenvectors**. In two dimensions there are two, at right angles, and the stretch factors
(the **eigenvalues** λ₁ ≥ λ₂ ≥ 0) are exactly the variances of the data along them. The
first principal component is the eigenvector with the larger eigenvalue.

Any starting direction is a mix of the two eigenvectors. Multiplying by C stretches the
first part by λ₁ and the second by λ₂, so after every step the unwanted part is smaller,
relative to the wanted one, by the factor λ₂/λ₁. Rescaling to length one changes nothing
about the direction. The line therefore turns towards the long axis of the cloud, and
`variance along it` never goes down on the way.

The ratio λ₂/λ₁ sets the speed, and the three inputs differ in it:

- In **A long diagonal cloud: settled in four steps** the variances along the two axes of
  the cloud are 4.85 and 0.22. The unwanted part shrinks more than twentyfold per step; the
  first step alone takes the variance along the line from 2.91 to 4.85.
- In **A nearly round cloud: the direction creeps** they are 3.75 and 2.58, a ratio of
  0.69. Each step removes less than a third of the remaining error, and the line needs 25
  iterations. Only 59% of the variance is kept, because a nearly round cloud has no
  direction that is much better than the others.
- In **An upright cloud, starting at right angles to it** the ratio is nearly as good as in
  the first input, but the start points along x while the cloud stands along y. The start
  contains almost none of the wanted eigenvector, so the first step barely moves the line
  (the variance along it goes from 0.26 to 0.30). The small part then grows sixteenfold per
  step, and the line swings upright within the next three steps.

The projection keeps the coordinate v · p of each point p and discards the rest. Among all
lines through the mean, this one leaves the smallest total squared distance between the
points and their projections: the largest variance kept and the smallest error made are the
same choice.

## Cost

| Measure | Cost |
|---|---|
| Centre and covariance | O(n · d²) |
| One power iteration | O(d²) |
| Iterations | about log(1/tolerance) / log(λ₁/λ₂) |
| Project | O(n · d) per component |
| Memory | O(d²) for the matrix |

n is the number of points and d the number of coordinates (2 here).

## Pitfalls

- **Centre first.** Without it the "direction of greatest variance" mostly points from the
  origin to the mean of the data.
- **Units decide the answer.** A coordinate in millimetres has a million times the variance
  of the same one in metres and will be the first component. Put features on comparable
  scales unless their units are already meaningful.
- **Equal variances.** If λ₁ = λ₂ every direction is as good as any other and the iteration
  has nothing to converge to; if they are close it is slow. An iteration limit is needed.
- **A start exactly at right angles** to the answer never finds it: it is an eigenvector
  itself, and C only stretches it. A random start makes this practically impossible.
- **A direction has no sign.** v and −v describe the same line, so two correct
  implementations can report opposite vectors.
- **Outliers.** Variance squares distances, so a few far points can turn the component
  towards themselves.
- **Large variance is not the same as usefulness.** The direction that separates two classes
  may be one along which the data hardly varies.

## In practice

PCA is the standard way to reduce many correlated measurements to a few: for plotting
high-dimensional data in two dimensions, compressing it, removing noise, and decorrelating
features before another model. Further components are found by removing the first from the
data and repeating; each is at right angles to those before. Libraries do not usually form
the covariance matrix. They take the **singular value decomposition** of the centred data,
which gives all components at once and loses less precision, or a randomised version of it
when only the first few are needed from a very large matrix. Power iteration itself is the
core of those randomised methods and of PageRank, which is the same computation on the
matrix of links between web pages.
