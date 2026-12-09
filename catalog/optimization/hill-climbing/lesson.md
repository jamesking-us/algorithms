## The idea

You are somewhere on a landscape in fog. You cannot see the summit, but you can feel the
ground a step away in each direction. **Hill climbing** does the obvious thing: look at the
neighbouring positions, step to the highest one if it is higher than where you stand, and
repeat. When no neighbour is higher, stop.

Here a position is a point (x, y) and its **height** is the value being maximised. The
neighbours are the positions one fixed step away: north, east, south and west, or those four
and the four diagonals.

On screen the labelled ball is the climber. In each round the small balls that appear around
it are its neighbours, evaluated one at a time. The best of them turns orange, the climber
moves there, and the blue trail grows by one step. The Evaluations counter is the number of
heights the algorithm has asked for.

## Why it works

Two facts make the algorithm correct for what it claims, and limit what it can claim.

- **Every step goes up.** The climber moves only to a neighbour that is strictly higher, so
  the height variable rises with every move and no position is visited twice. The positions
  it can reach form a finite lattice, so the climb must end.
- **It ends at a local maximum.** The loop stops exactly when no neighbour is higher. That is
  all the stopping rule knows: nothing here is higher *within one step*.

A **local maximum** need not be the highest point of the landscape. **Two hills: a lucky
start** begins on the slope of the higher hill and climbs to within a step of its summit.
**Two hills: stuck on the lower one** runs the same code on the same landscape from another
start, and stops at 0.59 on a hill that is 0.6 high while a hill of height 1 stands across
the valley. Which summit you reach depends only on where you start: each hill has a **basin
of attraction**, and the climber stays in the one it began in.

The cheapest remedy is to try again from somewhere else. **Random restarts find the higher
hill** makes the same stuck climb and then three more from random positions. The green ball
is the best summit so far; a climb that ends lower is removed, and one that ends higher takes
its place. The second climb ends on the lower hill again, a shade higher than the first, so it
takes over. The third finds the higher hill, and the fourth is discarded.

## Cost

| Measure | Cost |
|---|---|
| Evaluations per step | one per neighbour: 4 or 8 here |
| Steps in one climb | roughly the distance to the summit divided by the step size |
| Evaluations in one climb | s · k, for s steps and k neighbours |
| With restarts | the sum over all the climbs |
| Memory | O(1): the current position, and the best one when restarting |

With d coordinates there are 2d neighbours along the axes and 3^d − 1 with diagonals, so
looking in every diagonal direction stops being affordable beyond a few dimensions.
There is no bound on how good the answer is. Hill climbing is a **heuristic**.

## Pitfalls

- **Local maxima.** The stuck run above. Restarts help when good basins are large enough to
  be hit by chance.
- **Ridges.** **A ridge: four directions stall** has a narrow crest rising to the north-east.
  The climber walks north onto the crest and stops at height 0.5: north, east, south and west
  all lead down off the sides, although the ridge itself keeps rising. **The same ridge with
  eight directions** has a diagonal neighbour that lies along the crest, and follows it to
  0.91. The neighbourhood decides which positions count as summits.
- **Plateaus.** On flat ground no neighbour is strictly higher, so the climber stops at once.
  Allowing sideways moves helps, but then the walk needs a limit or it may never end.
- **Step size.** The climber cannot stop closer to a summit than its grid allows: the lucky
  run ends at 0.977, not 1. A large step is fast and can jump over a narrow hill; a small one
  is precise and slow. Pattern search methods shrink the step each time the climb stalls.
- **Reading one run as proof.** With restarts the answer depends on the random seed.

## In practice

Hill climbing is the base of **local search**. For problems whose answers are arrangements
rather than points, a neighbour is a small change: swap two cities in a tour, flip one
variable of a formula, move one lecture in a timetable. It is often the last stage of a
larger method, polishing an answer found some other way.

Most of its relatives exist to escape local maxima. **Simulated annealing** sometimes
accepts a step down. **Tabu search** forbids going straight back. **Genetic algorithms** and
**particle swarms** search from many positions at once. When the landscape is smooth and its
slope can be computed, **gradient ascent** replaces the look around with one calculation and
takes steps in proportion to the slope.
