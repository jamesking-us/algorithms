## The idea

A **support vector machine** separates two classes of points with a straight line
w·p + b = 0, and of all the lines that separate them it picks the one with the widest
**margin**: the empty strip between the lines w·p + b = +1 and w·p + b = −1. The strip is
2 / |w| wide, so a wide margin means a short w. Each point k has a class y_k of +1 or −1, and
asks to be on its own side with room to spare: y_k (w·p_k + b) ≥ 1.

Real data rarely allows that for every point, so the **soft-margin** version lets point k fall
short by a slack ξ_k and charges C for every unit of slack:

    minimise ½|w|² + C Σ ξ_k   subject to   y_k (w·p_k + b) ≥ 1 − ξ_k,  ξ_k ≥ 0

C is the price of a mistake. A large C insists on getting every point right; a small C will
accept a few points inside the strip, or on the wrong side, for a wider margin.

This topic solves the problem in its **dual** form. Every point gets a multiplier α_k
between 0 and C, and the line is built from them: w = Σ α_k y_k p_k. Training is **sequential
minimal optimisation** (SMO): each step picks the pair of points that most break the
conditions for an optimum, the **maximal violating pair**, and moves their two multipliers
together, one up and one down so that Σ α_k y_k stays 0, as far as helps.

On screen the two classes are coloured. The highlighted line is the boundary and the two plain
lines are the margins. The two points being adjusted are paired on the plane, and the table
**alpha** holds every multiplier. A point whose α is above zero is a **support vector** and
carries a diamond. `violation` in Variables says how badly the worst pair breaks the
conditions; training stops when it falls below 0.001. At the end `support vectors` and
`training errors` give the counts.

## Why it works

Only the points with α above zero appear in w = Σ α_k y_k p_k, and the conditions for an
optimum say which those are: α_k = 0 for a point safely outside the margin, 0 < α_k < C
for a point exactly on its margin line, and α_k = C for a point inside the strip or on the
wrong side. Every other point could move, or vanish, without changing the answer. In **Two
classes with room between them** twelve points train in 19 steps, and only three of them
end with α above zero: those three diamonds sit exactly on the two margin lines, and the
margin is 2.96 wide.

The quantity y_k − w·p_k is the b that would put point k exactly on its own margin. At the
optimum every free support vector asks for the same b, and every other point for a b on the
correct side of it. The maximal violating pair is the pair whose requests disagree most, and
`violation` is that disagreement. Moving the pair's multipliers changes w by a multiple of
(p_i − p_j), which brings their requests together; the objective along that direction is a
parabola, so the best move has a closed form, cut short if a multiplier would leave [0, C].
Each step makes the dual objective larger, and the dual is bounded, so the steps converge.

**One outlier, large C: the margin squeezes** adds one point of the right-hand class deep on
the left at (−0.5, 2.5). With C = 100 the machine must get it right whatever the cost, and
after 61 steps the line has tilted to pass between the outlier and its neighbours: the
margin shrinks from 2.96 to 0.74, and the outlier's α of 3.65 is by far the largest.
**The same outlier, small C: the margin ignores it** uses C = 0.3. The outlier's multiplier
rises to C and stops there, so its pull on w is capped; the line comes out almost exactly the
line of the clean data, and `training errors` reports the one point it gave up on. In
**Overlapping classes: a soft margin** no line separates the classes at all. Seven points end
as support vectors, four of them at the limit 0.3 because they lie inside the strip or
beyond it, and one point stays on the wrong side.

## Cost

| Measure | Cost |
|---|---|
| Choosing the pair | O(n): every point's request y_k − w·p_k, with w kept up to date |
| Moving the pair | O(1) with a straight line: w changes by d·(p_i − p_j) |
| Number of steps | often a small multiple of n; it grows with C and with overlap between the classes |
| Training in total | roughly O(n²) to O(n³) in practice for kernel machines |
| Memory | O(n) for the multipliers |

n is the number of points. With a kernel instead of a straight line, w is never formed and
each request needs a sum over the support vectors, which is why kernel training keeps a
cache of kernel values.

## Pitfalls

- **C is not optional.** The right value depends on the data and its scale; it is chosen by
  cross-validation, usually on a logarithmic grid.
- **Scale the features.** The margin is measured in the units of the coordinates, so a
  feature measured in thousands swamps one measured in fractions.
- **The tolerance matters.** Training stops when no pair breaks the conditions by more than
  0.001, not at the exact optimum. A tighter tolerance costs many more steps for little
  change in the line.
- **Coincident points of opposite classes** make the parabola flat. The step then goes
  straight to a limit; without that guard the step size divides by zero.
- **The output is not a probability.** w·p + b is a distance-like score. Probabilities need
  a separate calibration step, such as Platt scaling.
- **A step limit.** `max_steps` limits training; if it is reached, a note says that some
  pair still breaks the conditions.

## In practice

The pair choice here is the one LIBSVM uses in its simplest form; production solvers add a
second-order pair choice, shrinking of points that are clearly settled, and a kernel cache.
For a straight-line machine on large or sparse data, LIBLINEAR's dual coordinate descent and
stochastic sub-gradient methods such as Pegasos are much faster. The **kernel trick** replaces
the dot product p_i·p_j with a kernel such as the Gaussian exp(−γ|p_i − p_j|²), which draws
curved boundaries with exactly the same training procedure. SVMs were the default classifier
for text and images before deep learning, and remain a strong choice for small, carefully
featurised data sets.
