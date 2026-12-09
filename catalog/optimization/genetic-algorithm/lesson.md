## The idea

Some problems give you a way to **score** a candidate answer but no way to work out the best
one directly. A genetic algorithm searches such problems by imitating breeding. It keeps a
**population** of candidates, and from each generation it makes the next one in three steps:

1. **Selection.** Fitter candidates are more likely to become parents.
2. **Crossover.** A child takes some of its values (its **genes**) from one parent and the
   rest from the other.
3. **Mutation.** Now and then a gene is nudged by a small random amount.

Here a candidate is a position on a landscape, so it has two genes, x and y, and its
**fitness** is the height of the ground beneath it. The goal is the top of the highest hill.

On screen each white ball is one individual. Selection is a **tournament**: a blue line joins
two individuals picked at random, and the higher one turns orange: it is a parent. A yellow
ball is a newborn child. It appears where its parents' genes put it, then jumps if it
mutates. When the new generation is complete the old one disappears. The chart follows the
best and the mean fitness of each generation.

## Why it works

Nothing in the algorithm knows where the hills are. It works because of three pressures that
pull in different directions:

- **Selection concentrates.** An individual on high ground wins most of its tournaments, so
  its genes are copied into several children. Low ground empties.
- **Crossover recombines.** A child with x from one good parent and y from another can land
  somewhere neither parent has been. Watch children appear at the corners of the rectangle
  their two parents span.
- **Mutation explores.** Selection and crossover only shuffle gene values that already
  exist. Mutation is the only source of new ones.

**No mutation: the population stalls** removes the third pressure. Within a few generations
every individual is a copy of the same one, and the best fitness never rises above what the
first random population happened to contain. This is **premature convergence**. Compare it
with **Two hills**, which starts from the same population but mutates, and climbs to the top
of the higher hill.

One more rule is in play: **elitism**. The best individual is copied unchanged into the next
generation before any breeding, which is why the best-fitness line on the chart never falls.
The mean can fall, because mutation sometimes throws a child off a hill.

## Cost

| Measure | Cost |
|---|---|
| Fitness evaluations | population × generations |
| Other work per child | O(1): two tournaments, one crossover, one mutation |
| Memory | O(population) |

There is no worst-case bound on the quality of the answer. A genetic algorithm is a
**heuristic**: it usually finds a good answer and gives no promise that it is the best one.
In real uses the fitness evaluation dominates the running time (it might be a simulation),
so the Evaluations counter is the number that matters.

## Pitfalls

- **Too little mutation** and the population converges on whatever it found first. **Too
  much** and children forget what their parents learned: the search becomes random.
- **Too much selection pressure.** If only the very best ever breed, diversity is gone in a
  few generations. A tournament of two is gentle on purpose.
- **Forgetting elitism.** Without it the best answer so far can be lost to an unlucky
  mutation.
- **Reading one run as proof.** The result depends on the random seed. A fair comparison of
  two settings needs many runs of each.
- **Using it where something exact exists.** On a smooth landscape with one hill, gradient
  ascent is faster and exact. Genetic algorithms earn their keep when the landscape is rugged,
  discrete or has no usable slope.

## In practice

Genetic algorithms are used for scheduling and timetabling, circuit and antenna layout,
tuning the settings of other algorithms, and evolving the structure of neural networks. Real
candidates are rarely two numbers: they are bit strings, orderings or trees, each with its
own crossover and mutation operators. Close relatives are **evolution strategies** and
**differential evolution**, which adapt the size of mutations as they go, and **particle
swarm optimisation**, where candidates move rather than breed.
