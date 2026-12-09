## The idea

To find the lowest point of a smooth function, start anywhere and walk downhill. The
**gradient** of the function at a position is the list of its slopes, one per coordinate. It
points in the direction in which the function rises fastest, so the opposite direction is
the steepest way down. **Gradient descent** repeats one line:
`position = position − rate × gradient`.

The **learning rate** scales the step. Because the step is the rate times the gradient,
steps are long where the ground is steep and shrink as it levels out. The walk stops when the
slope is nearly zero.

Unlike the other landscapes in this module, **here lower is better**: the surface is a cost
to be minimised, and the aim is the bottom of the bowl. The bowl is
`f(x, y) = a·(x − cx)² + b·(y − cy)²`, whose gradient is `(2a·(x − cx), 2b·(y − cy))`. Nothing
is measured or estimated: the code computes the gradient from this formula.

On screen the ball is the current guess and the blue trail is where it has been. The chart
follows the value of the function, and the slope variable is the length of the gradient: the
stopping test. Evaluations counts gradient computations, one per step.

## Why it works

For a small enough step, moving against the gradient must lower the function: to first
order the change is −rate × slope², which is negative wherever the slope is not zero.
"Small enough" is the whole difficulty, and this bowl lets us say exactly what it means.

Along x, one step turns the distance from the bottom, `d`, into
`d − rate·2a·d = (1 − 2a·rate)·d`. So every step **multiplies** the distance along x by the
same factor, `1 − 2a·rate`, and along y by `1 − 2b·rate`. Everything visible follows from the
size of those factors.

| Factor | What you see | Input |
|---|---|---|
| between 0 and 1, not close to 1 | a direct approach, each step shorter than the last | **A good learning rate**: 0.6 and 0.64 |
| just below 1 | the same path, hardly moving | **Rate too small: it crawls**: 0.98 |
| between −1 and 0 | each step jumps past the bottom and lands nearer on the other side | **A long valley**, across it: −0.8 |
| below −1 | each step lands farther away than it started | **Rate too large: it overshoots**, along x: −1.16 |

The rate must therefore be below 1/a and below 1/b: the **steepest** direction sets the
limit. In **Rate too large: it overshoots** the guess starts right beside the bottom and is
thrown from side to side until it is pinned against the edge of the map. On an unbounded
plane the value would grow for ever.

**A long valley: zig-zag and crawl** shows why the limit hurts. The bowl is 13 times steeper
across (b = 2) than along (a = 0.15). The rate has to stay below 1/b = 0.5 or the guess
flies out sideways, and at 0.45 the factor along the valley is 0.865: after the zig-zag
dies away, the guess creeps along the valley floor. The ratio of the steepest to the
shallowest direction is the **condition number**, and the number of steps grows in
proportion to it.

## Cost

| Measure | Cost |
|---|---|
| One step | one gradient: O(d) for d coordinates here; in machine learning, one pass over the data used |
| Steps to get within ε of the bottom of a bowl | O(κ · log(1/ε)), where κ is the condition number |
| With a rate above the limit | no number of steps is enough: the walk diverges |
| Memory | O(d) |

The good rate reaches a slope below 0.01 in 14 steps and the valley in 31. The small rate has
covered less than half the distance when its 30 steps run out. The log(1/ε) says that each
step removes a fixed fraction of the remaining distance: the chart falls like a decaying
exponential.

## Pitfalls

- **Choosing the rate.** Too small wastes steps; too large diverges. The safe limit depends
  on the steepest direction, which is rarely known in advance. If the value on the chart
  ever rises, the rate is too large.
- **Badly scaled problems.** A long valley forces a small rate and many steps. Rescaling the
  coordinates so the bowl is rounder is often the cheapest fix; this is why data is
  normalised before training a model.
- **It finds a flat place, not the best place.** The stopping test is "the slope is nearly
  zero". On a function with several dips that is true at the bottom of each of them, and
  on saddles and plateaus as well. Only for a bowl (a **convex** function) is a flat place
  the global minimum.
- **A wrong gradient.** A sign error or a missing factor still produces a walk, just not a
  downhill one. Check a hand-written gradient against finite differences.
- **Stopping on the step limit.** Running out of steps is not convergence. The crawl ends
  with the slope still at 2.9.

## In practice

Gradient descent trains most machine-learning models. There the function is the error of the
model over the training data, the coordinates are its parameters (millions of them), and each
step uses the gradient of a small random batch of the data: **stochastic gradient descent**.
The zig-zag in a valley is the standard motivation for **momentum** and for adaptive
methods such as **Adam**, which give each coordinate its own effective rate.

When the function is cheap and smooth, **line search** chooses the rate afresh at every
step, and **Newton** and **quasi-Newton** methods such as L-BFGS use curvature to jump
straight towards the bottom of the local bowl. Holding the guess at the edge of the map, as
this implementation does, is the simplest case of **projected gradient descent**, which
handles constraints by stepping and then moving back to the nearest allowed position.
