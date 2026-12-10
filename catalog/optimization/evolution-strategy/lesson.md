## The idea

The simplest evolutionary algorithm has a population of one. A **parent** point makes one
**child** per generation by adding random Gaussian noise to each coordinate. If the child is
at least as good, it becomes the new parent; otherwise it is thrown away. This is the
**(1+1) evolution strategy**: one parent, one child, and the better of the two survives. It
needs no gradient, only the ability to compare two values.

The size of the noise, the **step size** `sigma`, decides everything. Steps too small crawl;
steps too large almost always land somewhere worse. So the strategy adapts it with the
**one-fifth success rule**: after a success the steps grow, after a failure they shrink, and
the factors are chosen so that sigma stays put when one child in five succeeds.

The map shows the function, coloured by `log(1 + f)`. The point labelled parent leaves a red trail.
Each child appears where it lands; a worse one turns grey before it disappears. The yellow
circle round the parent has radius `sigma`: most children land within about this distance.
`successes` counts the children that won. The chart **progress** plots `log₁₀` of the
parent's value and of sigma, so the two can be compared generation by generation.

## Why it works

Near a smooth point the function looks like a slope. A tiny step then succeeds half the
time, because half of all directions go downhill. A step much longer than the distance to the
minimum almost never succeeds. Somewhere in between is the step size that makes the most
progress per generation, and for many functions the success rate there is about one fifth.
Rechenberg found this in the 1970s for the sphere and for a corridor.

The rule turns that into feedback. Each success multiplies sigma by `grow`; each failure
divides it by `grow^(1/4)`. Four failures undo one success, so sigma is unchanged on average
when one child in five succeeds. A higher success rate means the steps are too timid and sigma
grows; a lower one means they are too bold and it shrinks. Since sigma keeps tracking the
distance to the minimum, the error shrinks by a roughly constant factor each generation:
**linear convergence**, a straight line down in the chart.

## Cost

Each generation costs one evaluation of the function and `O(n)` work in `n` dimensions. The
progress per generation shrinks like `1/n`, so the number of generations needed grows in
proportion to the dimension.

**Steps far too small: they grow** starts with sigma at 0.05, a hundred times smaller than the
distance to the minimum. Most children succeed, sigma doubles again and again, and the parent
runs downhill, its value falling from about 28 to about 0.02 in fifty generations.
**No adaptation: a crawl** is the same start with sigma fixed at 0.05: nearly half the
children succeed, but each gains so little that after fifty generations the value has barely
moved. **Steps far too large: they shrink** starts with sigma at 2.5. Almost every child
misses; sigma shrinks to about 0.19, and then the parent homes in. **A narrow curved valley**
is the hard case: any step not along the valley floor climbs a wall, so the success rate
drops, sigma shrinks to about 0.05, and progress along the curved floor is slow.

## Pitfalls

- **The initial step size.** Adaptation fixes a bad start, but a start far too small wastes
  generations doubling, and one far too large wastes them failing.
- **Narrow valleys.** One sigma for every direction is a poor fit for a valley that is steep
  across and shallow along. **CMA-ES** adapts a whole covariance matrix, so that the children
  fall along the valley.
- **Local minima.** The (1+1) strategy accepts only improvements, so it settles into the
  first dip it finds. Restarts, or a larger population, help.
- **Noise.** With a noisy function, a lucky child can win by chance and lock in a bad parent.
  Re-evaluating the parent, or averaging, protects against it.
- **Ties.** Accepting a child that is merely as good lets the search drift across flat
  regions; accepting only strictly better children can stall there.

## In practice

Evolution strategies are used where gradients are unavailable or meaningless: tuning
simulations and engineering designs, and hyperparameters of other algorithms. The
covariance-adapting CMA-ES is the standard tool for hard black-box problems in up to a few
hundred dimensions, and large populations of perturbed parameters, evaluated in parallel, have
been used to train neural network policies for reinforcement learning.
