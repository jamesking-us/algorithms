## The idea

A random walker starts at the origin of a square lattice. At every step it picks one of
the four directions, up, right, down or left, with equal chance and moves one unit. The
plane on the left shows each walker as a dot with its trail behind it. The chart on the
right plots the distance from the start against the number of steps, beside the curve
`√n`. With several walkers the chart shows the *root mean square* distance: square each
walker's distance, average, and take the square root.

**One walker, 90 steps** shows how noisy a single walk is: the distance wanders above and
below `√n` and ends at 8.94, near `√90 ≈ 9.49` by luck as much as by law. **Four walkers, 40
steps** and **Eight walkers: the average settles on √n** show that averaging over walkers
pulls the curve onto `√n`. **Self-avoiding: trapped after 68 steps** is a different walk:
the walker never steps onto a site it has already visited. The Variables panel shows how
many unvisited neighbours it had to choose from; after 68 steps it has none left, turns
grey and stops.

## Why it works

Write the position after `n` steps as the sum of the steps, `S = s₁ + s₂ + … + sₙ`, each a
unit vector in a random direction. The squared distance is

`|S|² = Σ |sᵢ|² + Σ_{i≠j} sᵢ · sⱼ = n + Σ_{i≠j} sᵢ · sⱼ`.

Each `sᵢ · sⱼ` with `i ≠ j` averages to zero, because the two steps are independent and
each direction is as likely as its opposite. So the *expected squared distance* is exactly
`n`, and the root mean square distance is `√n`. The walker does get away from the start,
but only as the square root of time: to go twice as far takes four times as many steps.

The self-avoiding walk breaks the independence that the argument relies on: every step
depends on the whole history. It spreads out faster than `√n` while it can (its typical
size grows like `n^(3/4)` in two dimensions), but it can also wall itself in, as the last
input shows.

## Cost

Each step of a simple walk is one random number and one addition: `O(1)` time. Keeping
the path costs `O(n)` memory, which is needed only to draw it. A self-avoiding walk must
also remember every visited site, in a hash set, to check its next step in `O(1)`.
Generating long self-avoiding walks *uniformly* is much harder: walks that grow step by
step like this one are biased, and almost all of them trap themselves long before a few
hundred steps.

## Pitfalls

- **Expecting a single walk to follow `√n`.** It only does so on average; one walk can be
  much nearer or farther, as **One walker, 90 steps** shows.
- **Averaging the wrong thing.** The mean of the distances is not `√n` (it is about
  `0.89·√n` in two dimensions); the square root of the mean *squared* distance is.
- **Biased random numbers.** Picking a direction with `random() % 4` from a poor generator,
  or rounding a floating-point number badly, makes the walk drift. Here each language uses
  the same SplitMix64 generator, so all eight draw the same walks.

## In practice

Random walks model diffusion: a molecule of ink in water, heat in a solid, a stock price in
the simplest financial models. The `√n` law is why diffusion is slow over long distances.
They also run algorithms: PageRank is the long-run behaviour of a random walk on the web,
Markov chain Monte Carlo explores a distribution by walking through it, and randomized
algorithms for 2-SAT and graph connectivity are random walks in disguise. Self-avoiding
walks are the standard model of a polymer chain, which cannot pass through itself.
