## The idea

Gradient descent needs the slope. **Nelder-Mead** needs only the value of the function at
points you choose, so it works when the slope is unknown, expensive or does not exist.

In two dimensions it keeps a triangle of three points, called a **simplex**. Each step looks
at the worst corner and tries to replace it with a better point on the line from that corner
through the middle of the other two (the **centroid**):

- **Reflect:** the mirror image of the worst corner on the far side of the centroid.
- **Expand:** if the reflection beats every corner, try twice as far along the same line.
- **Contract:** if the reflection is no better than the middle corner, try halfway, either
  just outside the triangle or just inside it.
- **Shrink:** if even the contraction fails, pull both other corners halfway towards the best
  one.

It stops when the three corners' values agree to within a tolerance.

On screen the triangle is drawn over the contour field, with corners A, B and C. The best
corner is green, the worst orange. Trial points appear as diamonds labelled reflect, expand or
contract. A trial that loses turns grey and is ruled out. The chart plots the best value at
each iteration, and the variables show the move taken and the number of evaluations so far.

## Why it works

Reflecting the worst corner moves the triangle away from high ground, a little like a crude
slope estimate: the line from the worst corner through the centroid points roughly downhill.
The other moves adjust the triangle's size and shape. Expansion makes it longer in a direction
that keeps paying off. Contraction and shrinking make it smaller when it has overshot. The
triangle stretches along valleys and shrinks around a minimum, so it adapts to the landscape
without ever computing a derivative.

**A tilted bowl: stretch out, then close in** starts with a small triangle in the top-left
corner. The first three moves are all expansions: each step doubles the reach, and the best
value falls from 5.6 to 0.49 in three iterations. Then reflections and contractions take
over and the triangle closes in on the bottom. After 13 iterations and 28 evaluations the
corners agree to within 0.001.

**A curved valley: the triangle turns to follow it** uses a banana-shaped valley whose floor
bends along y = x². A method that steps straight downhill zig-zags across a valley like this.
The triangle instead lengthens along the floor with expansions, and contracts to turn where
the floor bends. Reaching the bottom at (1, 1) takes 32 iterations: 10 reflections,
9 expansions and 13 contractions.

**A steep valley: no point on the line helps, so shrink** starts a large triangle across a
narrow, steep valley. The first iteration contracts. In the second, neither the reflection
nor the contraction beats the worst corner, so the only move left is a shrink, which costs two
new evaluations. The best value drops from 4.39 to 0.14 at once, and the smaller triangle then
contracts its way along the valley floor.

## Cost

| Measure | Cost |
|---|---|
| Evaluations per step | 1 (a reflection that is accepted), 2 (expansion or contraction), or d + 2 with a shrink |
| Memory | O(d²): d + 1 corners of d coordinates |
| Steps | no bound in general |

In d dimensions the simplex has d + 1 corners. Each step still evaluates only one or two
new points, which is what makes the method cheap per step.

## Pitfalls

- **No guarantee.** McKinnon found smooth convex functions in two dimensions on which
  Nelder-Mead converges to a point that is not a minimum. It is a heuristic.
- **The stopping test can be fooled.** Three corners on the same contour line have equal
  values without being at the bottom. A second test on the size of the triangle helps.
- **A flat start.** If the three corners are on one line, the triangle can never leave it.
- **Many dimensions.** Performance falls off quickly beyond about ten variables.
- **Noise.** Small random errors in the values can reorder the corners and send the triangle
  the wrong way.

## In practice

Nelder-Mead is the default `fmin` in SciPy and `fminsearch` in MATLAB. It is popular for
fitting a few parameters to an expensive or noisy model, tuning a simulation, and for
functions with kinks where the gradient is unreliable. The coefficients used here (1, 2, ½
and ½) are the standard ones. Variants adapt them to the dimension, restart with a fresh
triangle when the simplex degenerates, or combine the simplex idea with occasional
gradient-like steps.
