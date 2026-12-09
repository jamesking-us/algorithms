## The idea

A **Hopfield network** is a memory that you query with a damaged copy of what you want. It
has n units, each either +1 (on) or −1 (off), and a weight between every pair of units. Here
the units are the 25 cells of a 5 × 5 picture.

**Storing** uses the Hebbian rule, "units that fire together wire together": the weight
between units i and j is the sum, over the stored patterns, of x_i · x_j. Two cells that are
equal in most patterns get a positive weight and pull each other the same way; two cells
that usually differ get a negative weight and push each other apart. No unit connects to
itself. Storing is a single pass; there is no training loop.

**Recall** starts from a picture and updates one unit at a time. A unit adds up its
**input**, the weighted sum of every other unit's state, and takes its sign: on if the input
is positive, off if it is negative, unchanged if it is exactly 0. A **sweep** visits every
unit once in a fresh random order drawn from the **seed**. When a whole sweep changes
nothing, the state is stable, and with luck it is one of the stored pictures.

On screen the grids **pattern 1**, **pattern 2**, ... show the stored pictures with on cells
lit. The **state** grid starts as the input **start** and changes as recall runs: each
update reads one cell, and a cell that flips is redrawn. The **energy** chart gets a point
for every flip, plotted against the number of updates so far, and the variables show the
sweep and how many cells flipped in it. At the end the **overlap** with each stored pattern
is shown: the number of cells that agree minus the number that disagree, so 25 means an
exact match and −25 its exact negative.

## Why it works

Hopfield's insight was an **energy** for every state:

    E = −½ · Σ_i Σ_j w_ij · s_i · s_j

The part of E that involves unit i is −s_i · input_i. Setting s_i to the sign of its input
makes that part as low as it can be, so every flip lowers E and no update can raise it.
There are only finitely many states, so recall must stop. The Hebbian weights make each
stored pattern the bottom of a valley: in a stored pattern every unit agrees with the
pattern's own contribution to its input, n − 1 votes, and the other patterns only add noise.

In **A T with five units wrong comes back**, two patterns are stored, a T and an L, and the
start is a T with five cells wrong. Each of those five cells is outvoted by the twenty
correct ones; the first sweep flips exactly those five, the energy falls from −92 to −292,
the second sweep changes nothing and the overlap with the T is 25.

**Three letters stored, a badly damaged X recalled** stores T, L and X and starts 8 cells away
from the X, 12 from the L and 14 from the T. The state rolls into the nearest valley: eight
flips in the first sweep, the energy drops from −8 to −276, and the X is recalled exactly.

**Start near the negative of T: the negative is stored too** shows a side effect of the
rule: E does not change if every unit is flipped, so storing a pattern also stores its
negative. The start is 23 cells away from the T but only 2 away from its negative; two flips
take it there (energy −200 to −292) and the overlap with pattern 1 is −25.

**Similar letters interfere: starting at E ends at C** stores T, O, E and C and starts *at*
the stored E. It does not stay: E and C differ in only five cells, so the C's contribution
to those cells outweighs the E's, and four flips in the first sweep and one in the second
turn the E into a C (energy −392 to −500). A stored pattern that is not a minimum cannot be
recalled at all.

## Cost

| Measure | Cost |
|---|---|
| Storing P patterns | O(P · n²) |
| One update | O(n): the weighted sum over the other units |
| One sweep | O(n²) |
| Memory | O(n²) weights |

Recall needs few sweeps in practice; here every input settles within three.

## Pitfalls

- **Capacity is small.** With random patterns, Hebbian storage works up to about
  0.14 · n patterns; beyond that recall errors grow quickly. For 25 units that is about
  three patterns, and letters are far from random, which is why four letters already fail.
- **Correlated patterns interfere.** Patterns that share many cells blur together, as the E
  and the C do. Rules other than Hebb's (the pseudo-inverse or Storkey rule) handle
  correlation better.
- **Spurious minima.** Besides the patterns and their negatives the energy has other valleys,
  such as mixtures of three patterns, and recall can stop in one of them.
- **Update one unit at a time.** Updating every unit at once from the old state can make the
  state flip back and forth between two pictures for ever; the energy argument holds only for
  one unit at a time.
- **The weights are too many to draw.** A 25-unit network has 300 distinct weights, so this
  topic shows the stored patterns rather than the weight matrix.

## In practice

Classic Hopfield networks are a model of associative memory and of the brain rather than a
practical store, but the energy idea runs through later work: Boltzmann machines make the
updates random, and **modern Hopfield networks** (2016–2020) use an energy with much
steeper valleys that can store exponentially many patterns. Their update rule turns out to
be the attention of Transformers. The same "minimise an energy one variable at a time" idea
is used to solve optimisation problems such as the travelling salesman approximately, and
appears in physics as the Ising model of magnetism.
