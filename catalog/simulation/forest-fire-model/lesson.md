## The idea

Barbara Drossel and Franz Schwabl (1992) described a forest with four rules. Every cell
of a grid is empty, a tree or burning, and all cells change at once, generation by
generation:

1. A burning cell burns out and becomes empty.
2. A tree with a burning neighbour (above, below, left or right) catches fire.
3. Any other tree is struck by lightning with a small probability `f`.
4. An empty cell grows a new tree with probability `p`.

On the grid, trees are green ("Tree"), fires are vermillion ("Burning"), a tree that
lightning has just set alight is yellow ("Struck by lightning"), and empty ground is
plain. The chart under the grid counts trees and burning cells after every generation.

The first two inputs switch growth and lightning off and light one fire in the middle, so
only rule 1 and rule 2 act. In **A dense forest: one fire crosses it** 70% of the cells
start as trees; the front spreads outwards as a diamond, with holes where the gaps are,
and after 16 generations 98 of the 99 trees are gone. **A thin forest: the fire dies
out** starts at 45%; the fire finds only a few trees joined to the first one, burns out
in five generations, and 63 of 67 trees survive.

The other two inputs start sparse and switch on growth (`p = 0.05`). In **Growth and
rare lightning: build-up, then a big fire** lightning strikes so rarely (`f = 0.003`) that
the forest fills up to 65 trees before a strike finds it joined up; the fire then burns
for ten generations and leaves 13 trees, and the build-up starts again. **Frequent
lightning: small fires keep the forest thin** has `f = 0.03`: 24 strikes start fires all
the time, none of them gets far, and the count of trees only wanders between about 20
and 40.

## Why it works

A fire spreads exactly along groups of trees joined side by side. Whether one spark burns
a small patch or the whole forest therefore depends on the **density** of trees: on a
large square grid with trees placed at random, a group that crosses the grid appears
suddenly at a density of about 59.3%, the site **percolation threshold**. Above it
(the first input) one fire crosses the forest; below it (the second) every group is
small.

With growth and lightning both on, the forest tunes its own density. Trees grow until
the forest is near the threshold; then a strike can burn a large cluster and push it back
below. When `f` is much smaller than `p`, the sizes of the fires follow a power law,
many small ones and a few huge ones, without anyone choosing a special parameter. This
is the standard example of **self-organised criticality**, next to the sandpile model.

## Cost

A generation looks at each of the `n` cells and its four neighbours: `O(n)` time. The
next generation is built from a copy of the current one, so the space is `O(n)` too.
Lightning and growth need one random number per tree without a burning neighbour and
one per empty cell. Studying the size distribution of fires needs very large grids and
`p/f` ratios in the thousands, so real studies run for millions of generations.

## Pitfalls

- **Updating in place.** A fire must spread one cell per generation. Updating cells in
  reading order from the grid being changed lets it race across a row in one generation.
  Always compute the next generation from the old one.
- **Which neighbours count.** Four neighbours and eight neighbours give different
  thresholds (about 59% and 41%) and differently shaped fronts.
- **Burning takes one generation.** In this model a fire lasts exactly one step; models
  where trees burn for several steps, or fires jump, behave differently.
- **Edges.** This grid does not wrap: a fire stops at the border. Wrapping lets fronts
  meet themselves on small grids.

## In practice

Real forest-fire records do show many small fires and a few large ones, and models of
this kind are used to argue for controlled burns: frequent small fires, as in the last
input, keep the forest from building up the fuel for a catastrophic one. The same
spreading rule describes epidemics on a contact network, the spread of rumours, and
cascading failures; its threshold behaviour is percolation theory, used for porous
rocks, networks and materials.
