## The idea

The **travelling salesman problem** asks for the shortest round trip that visits every city
once. Eight cities have only 2,520 different round trips, but the number grows as a
factorial, and for large maps nobody knows a fast exact method. **Ant colony optimisation**
is a heuristic for it, modelled on how real ants find short paths: each ant marks where it
walks, and later ants prefer marked ground.

The colony keeps one number for every road between two cities: the strength of its **trail**
(the pheromone). All roads start equal. Then, in every **iteration**:

1. Each ant builds a tour. It starts at a random city and repeatedly picks the next city
   by chance among those it has not visited. The chance of a city is proportional to its
   **appeal**: `trail^alpha × (1 / distance)^beta`.
2. Every trail **evaporates**: it is multiplied by `1 − evaporation`.
3. Every ant **deposits** `deposit / tour length` on each road of its tour. A shorter tour
   lays down more.

On screen the cities are the balls, and the band along each road shows the strength of its
trail. In the first iteration every choice is shown: the city an ant reaches turns orange and
its tour grows as a yellow line. After that each ant's finished tour is drawn in one step.
The best tour found so far is the red line. The chart follows the length of that best tour
and the mean length of the tours of each iteration.

## Why it works

Two things guide an ant, and the two exponents set their weight.

**Nearness** (`beta`) is a greedy rule: prefer the closest city. Alone it gives decent tours
and never improves on them. It is also wrong in a predictable way: always taking the
nearest city leaves stragglers that must be collected by long roads at the end. On this map
the nearest-neighbour tour from every one of the eight starting cities is longer than the
shortest tour.

**Trail** (`alpha`) is the colony's memory. A road that lies on short tours receives large
deposits from several ants, so it is chosen more often, so it receives more. Evaporation
makes this a competition: a road that stops being used loses half its trail in every
iteration here, and after ten iterations has a thousandth of it left.

In **Eight cities: the colony agrees on the shortest tour** the bands start as an even web.
An ant finds the shortest tour, of length 2.615, in the fourth iteration. The mean keeps
falling after that, as more ants follow the strengthening roads, and in the last three
iterations all five ants walk the same tour. The web has become a single loop.

The other three inputs remove or overweight one ingredient, on the same map.

- **Trails ignored: the ants never learn** (`alpha = 0`). Every ant is an independent
  random greedy walk. One of them does stumble on the shortest tour in iteration 11, so
  the best line drops, but the mean stays above 3.1 throughout: the colony is no more likely
  to walk that tour afterwards than before.
- **Distance ignored: slow and poor** (`beta = 0`). At first all roads look alike and the
  tours are uniformly random. The feedback still works, but it has only random tours to
  reinforce: the mean stays near 4 and the best tour found is 3.061.
- **Trails count for too much: stuck on an early tour** (`alpha = 3`, `beta = 1`). The
  feedback now outruns the search. From the seventh iteration every ant walks one tour, of
  length 3.502. It is not even the best tour the colony has seen: in the fourth iteration
  one ant found a tour of 3.040, but two ants walked the 3.502 tour, and two deposits beat
  one. It is very unlikely to change now: the roads off that tour have almost no trail left.

## Cost

| Measure | Cost |
|---|---|
| One ant's tour | O(n²): n choices, each weighing up to n cities |
| One iteration of m ants | O(m · n²), plus O(n²) for evaporation |
| Memory | O(n²) for the trails and the distances |

The first input runs 12 iterations of 5 ants: 60 tours out of the 2,520 possible. There is
no bound on the quality of the answer. On eight cities an exact method is instant; the
approach is meant for maps where 60 tours, or 60,000, are a vanishing fraction of the
possibilities.

## Pitfalls

- **Stagnation.** Once every ant walks the same tour, the search is over whether or not the
  tour is good. Raise the evaporation, lower `alpha`, or bound the trails from above and
  below as the Max-Min Ant System does.
- **Losing the best tour.** The basic method, as here, lets the colony drift away from the
  best tour it has seen. Keep that tour separately, as the red line does, and return it at
  the end. Variants also let it deposit extra trail (elitism).
- **No local search.** Ants find the right region; they are poor at the last improvements.
  Serious implementations polish each tour with 2-opt before the deposit.
- **Trails that underflow.** Evaporation multiplies, so an unused trail tends to zero. If
  every unvisited city has an appeal of zero, the choice by chance has nothing to choose
  from.
- **Many settings.** Ants, iterations, `alpha`, `beta`, evaporation and deposit interact.
  Values that suit one map need not suit another.

## In practice

Ant colony optimisation is used for routing and scheduling problems that can be phrased as
building a path step by step: vehicle routing, job sequencing, and routing in networks whose
loads change, where the trails adapt as the costs do. For the plain travelling salesman
problem, specialised methods are far stronger: the Lin-Kernighan heuristic gets within a few
per cent of the optimum on maps of millions of cities, and exact solvers such as Concorde
have proved optimal tours through tens of thousands.

The method belongs to the same family as genetic algorithms and particle swarms: a
population of cheap random searchers, plus a shared memory that biases later searches
towards what worked. Here the memory is the table of trails.
