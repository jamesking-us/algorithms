## The idea

A travelling salesman has to visit every city once and come back to where he started, and
wants the shortest round trip. Finding the best tour is hard, so in practice one builds a
good tour quickly and then improves it. The simplest way to build one is the
**nearest-neighbour** rule: from the city you are in, travel to the closest city you have
not visited yet. When none is left, go home.

On screen every pair of cities is joined by an edge, and the number on it is the distance.
The city the salesman is in is orange, and cities already left behind turn green. Each leg
of the tour is drawn in red, and the number in a city is its place in the tour: 1 for the
start, 2 for the next, and so on. `tour length` adds up the legs as they are drawn.

The tour is then handed to **2-opt**. It takes two legs that do not share a city, `a–b`
and `c–d`, both shown in orange, and asks whether `a–c` and `b–d` together are shorter.
The two new legs flash as they are measured. If they are shorter, the old legs go, the new
ones turn red, and the cities between `b` and `c` are visited in reverse order, so their
numbers change. 2-opt keeps sweeping over all pairs until a whole sweep finds nothing.

## Why it works

The nearest-neighbour rule always makes the locally cheapest move, and early on that is
usually a good move: the first legs are short. The trouble comes at the end. The cities
that were skipped because they were a little out of the way are still waiting, and the
salesman has to fetch them from wherever he happens to be, then make the long trip home.

**The nearest city first, and a long way home** shows this. From A the closest city is D,
1 away, and the next few legs are short too. Then the only cities left are F and E, at
opposite corners of the map: the legs G–F, F–E and E–A cost 10, 24 and 19, more than half
of the 74 in total. 2-opt removes these long legs with five exchanges and ends at 50,
which is the shortest tour of these cities.

The start matters. **The same cities from another start** begins in the far corner at E.
The greedy tour is 52 long this time, and one exchange brings it to 50.

2-opt only stops when no single exchange of two legs helps. That makes the tour a **local
optimum**, not necessarily the best one. **2-opt stops short of the best tour** ends at
44, while the shortest tour of those seven cities is 36. Reaching it would need several
legs to change at once, and no tour one exchange away is any shorter.

**Cities on a ring: nothing to improve** is the easy case. The closest unvisited city is
always the next one round the ring, the tour is the ring itself, and 2-opt tries every
pair and changes nothing.

## Cost

With `n` cities and a table of distances, each step of the nearest-neighbour rule looks at
up to `n` cities, so the tour costs `O(n²)` time. The table itself is `O(n²)` memory.

A 2-opt sweep tries `n(n − 3) / 2` pairs and prices each with four distances; an exchange
also reverses up to `n` cities. A sweep is therefore `O(n²)`. The number of sweeps is not
bounded by anything small in theory, but it is a handful in practice: the inputs here need
at most three.

On cities in the plane, the nearest-neighbour tour is typically about a quarter longer
than the best tour, and there are inputs where it is worse by a factor that grows like
`log n`. 2-opt usually takes it to within about five percent.

## Pitfalls

- **Forgetting the way home.** The last leg, back to the start, is part of the tour, and
  it is often the longest one. The greedy rule never looks at it while choosing.
- **Ties.** When two cities are equally close, the choice changes the tour. Pick by a fixed
  rule (here, the city that comes first) so that the result can be reproduced.
- **Taking the first tour as good enough.** The greedy tour often crosses itself. Two
  crossing legs can always be exchanged for two shorter ones, so at least run 2-opt.
- **Expecting 2-opt to find the best tour.** It finds a tour that no single exchange
  improves, as **2-opt stops short of the best tour** shows.
- **One-way distances.** Reversing part of the tour changes its length if going from `b`
  to `c` costs more than from `c` to `b`; then the four-distance saving is wrong.

## In practice

Nearest neighbour is the usual first tour for local search, along with greedy edge
matching and space-filling curves. It is also a reasonable heuristic for any routing
problem where a decision must be made at each stop with no look-ahead, such as a delivery
driver choosing the next drop.

Since the start city changes the result, a cheap improvement is to build the tour from
every possible start and keep the shortest. Better tours come from stronger improvement
moves, such as Or-opt, 3-opt and Lin–Kernighan, and from restarting the search from a
slightly perturbed tour. Exact solvers such as Concorde use a good heuristic tour as the
bound that lets them discard most of the search.

Compare this topic with 2-opt, which starts from a random order of the cities instead of
a greedy tour, and with the Held–Karp algorithm, which finds the best tour exactly by
dynamic programming at a cost of `O(n² · 2ⁿ)`. Christofides' algorithm, not shown here,
builds its tour from a minimum spanning tree and guarantees a length at most one and a
half times the best when the distances obey the triangle inequality.
