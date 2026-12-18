## The idea

Some functions are expensive to evaluate. One evaluation might mean training a model with a
given learning rate, or running a week-long experiment. Gradients are not available, and a
grid of a thousand tries is out of the question. **Bayesian optimization** looks for the
highest point with a dozen evaluations by thinking hard between them.

It keeps a **surrogate**: a cheap statistical model of the expensive function, fitted to the
points evaluated so far. For any `x` the surrogate gives two numbers, a **mean** (the best
guess of the value there) and a **standard deviation** (how unsure that guess is). The
uncertainty is close to zero at a point already evaluated and grows with the distance from
the nearest one. The next point to evaluate is then chosen by an **acquisition rule**. The
one used here is the upper confidence bound: take the `x` where

`mean + κ × standard deviation`

is highest. A high mean says "this looks good". A high deviation says "nobody has looked
here". The weight `κ` sets the balance. Evaluate there, refit, repeat.

On the plane `search` the orange line is the surrogate's mean and the two blue lines are the
mean plus and minus `κ` standard deviations. Green dots are evaluations and the purple one is
the best so far. The grey line is the function itself, drawn for the viewer: the search
only ever learns its height at the dots. Candidates are 41 evenly spaced values of `x`; three
are evaluated to start with, and the chart `progress` shows the best value after each
evaluation.

The surrogate is a Gaussian process and everything about it is computed in full, down to the
square roots. The function is not expensive at all: it is a sum of one or two bell-shaped
bumps given in the input, standing in for something that would be.

## Why it works

A **Gaussian process** starts from one assumption: the values at two points are correlated,
strongly if the points are close and hardly at all if they are far apart. The **kernel**
`k(a, b) = s² × exp(−(a − b)² / (2ℓ²))` puts a number on that, with a length scale `ℓ` of
0.1 here. Given `n` evaluations, the mean at `x` is a weighted sum of the observed values,
with weights that come from solving a linear system in the `n × n` matrix of kernel values
between the evaluated points. The variance at `x` is `s²` less the part of it that the
evaluations explain. The code solves both with a Cholesky factorisation.

In **smooth** the function is one broad bump. The three starting points already tilt the
mean upward to the right, the fourth evaluation lands at 0.6 with a value of 0.99, and the
rest of the budget goes on the neighbourhood of the top, with two looks further right.

**deceptive** has a low bump at 0.25, where the starting points are, and a taller, narrower
one at 0.8. The best starting point is on the low bump. With `κ = 2` the fourth evaluation
still goes to `x = 1`, the place furthest from anything known, and the fifth to 0.75, where
it finds 0.60 on the flank of the tall bump. The ninth evaluation is the top, 1.00 at 0.8.

**too-greedy** is the same function with `κ = 0.3`. The band is now so narrow that a known
0.5 beats an unknown anything. The search climbs to the top of the low bump, 0.60, and then
spends every remaining evaluation one grid step further out on either side of it. It never
evaluates a point right of 0.5.

## Cost

Fitting the surrogate to `n` evaluations factorises an `n × n` matrix: O(n³). A prediction
is O(n) for the mean and O(n²) for the variance, and each step makes one for each of the `g`
candidates. With 12 evaluations and 41 candidates that is nothing. The cubic term is what
limits the method to a few thousand evaluations, which is rarely a constraint when each one
is expensive.

## Pitfalls

- **The exploration weight decides the outcome.** **deceptive** and **too-greedy** differ in
  nothing else.
- **The length scale is a belief about the function.** Here it is fixed at 0.1 by hand. Too
  short and the surrogate says nothing between points; too long and it is confidently wrong.
  Practical tools fit it to the data, and refit as evaluations arrive.
- **Away from the data the mean returns to the prior.** The orange line falls back to 0 in
  unexplored regions. That is the model saying it does not know, not a prediction of 0.
- **Noise.** This page assumes an evaluation returns the exact value. Training runs do not;
  the usual fix is a noise term on the diagonal of the kernel matrix.
- **Dimensions.** A grid of candidates works in one dimension. In ten, the acquisition rule
  has to be optimised itself, and beyond a few dozen the method usually struggles.
- **The function here is a toy.** Two bumps on a line were drawn to make exploration matter.

## In practice

Bayesian optimization is the standard tool for tuning hyperparameters when each trial is a
full training run, and for planning laboratory experiments in chemistry and materials
science. Other acquisition rules are common: expected improvement, and drawing one random
function from the surrogate and maximising that, which is
[Thompson sampling](../../game-search/thompson-sampling/) again. For many cheap, partial
evaluations, [successive halving](../../optimization/successive-halving/) is the usual
partner: the surrogate proposes configurations and halving decides how long to train each.
