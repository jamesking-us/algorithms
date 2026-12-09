## The idea

A travelling salesman must visit every city once and come home, by the shortest tour.
Finding the best tour is hard. Improving a tour that already exists is easy, and **2-opt**
is the simplest way to do it.

Take two edges of the tour that do not share a city, and remove them. The tour falls into
two pieces. There is exactly one other way to join the pieces into a tour again: with two
new edges that connect the same four cities the other way round. If the two new edges are
shorter together than the two old ones, make the exchange.

The blue loop is the tour, and the two orange edges are the pair being considered. A
**sweep** tries every such pair in order. When an exchange helps, the tour is redrawn, the
orange edges jump to the two new edges, and the chart gets a new point. `tour length`
shows the current length. When a whole sweep finds nothing to exchange, the tour turns
green.

In the list of cities, an exchange is a reversal. If the old edges are `a–b` and `c–d`,
the stretch of the tour from `b` to `c` is turned around, which gives the edges `a–c` and
`b–d`.

## Why it works

Reversing a stretch does not change its own length, because the distance between two
cities is the same in both directions. So the whole change is four distances:

`saving = |ab| + |cd| − |ac| − |bd|`

Every exchange that is made shortens the tour. No tour can therefore come back, and since
there are finitely many tours the method must stop.

Two edges that cross are always worth exchanging. They are the diagonals of a four-sided
shape, and the two diagonals together are longer than two opposite sides. So the final
tour never crosses itself. **Six cities, three crossings** shows this three times.

The reverse is not true. A tour with no crossing, and with no pair of edges worth
exchanging, can still be longer than the best one. **Twelve cities in a random order**
ends at a length of 56.71, and the shortest tour of those cities is 55.47. 2-opt finds a
**local optimum**: a tour that no single exchange improves.

## Cost

A sweep considers `n(n − 3) / 2` pairs of edges for `n` cities. With a table of all
distances, computed once, each pair costs four lookups. An exchange also reverses up to `n`
cities. One sweep is `O(n²)`, and the table takes `O(n²)` memory.

How many sweeps are needed is harder to say. In practice it is a handful.
**Twelve cities in a random order** makes 9 exchanges over three sweeps and goes from
98.45 to 56.71. **Already optimal: nothing to exchange** considers its 35 pairs once and
stops. In theory there are inputs, even with cities in the plane, where the number of
exchanges grows exponentially.

Lengths, unlike the distances in a nearest-pair search, cannot be compared squared: a
tour's length is a sum, and a sum of squares orders tours differently. The table holds
true distances.

## Pitfalls

- **The ends of the reversal.** With the edges at positions `i` and `j` of the tour, the
  cities to reverse are those from `i + 1` to `j`. Off by one, and the result has the
  wrong edges or is not the tour that was priced.
- **Neighbouring edges.** Two edges that share a city cannot be exchanged. That includes
  the first and the last edge of the list, which meet at the starting city.
- **Recomputing the length.** Adding up the whole tour for every pair makes a sweep
  `O(n³)`. The saving needs only four distances.
- **Rounding.** A saving that should be zero may come out as a tiny positive number, and
  the search can then swap back and forth for ever. Accept an exchange only if it saves
  more than a small margin: here 10⁻⁹.
- **One-way distances.** If going from `b` to `c` costs more than from `c` to `b`, turning
  a stretch around changes its length, and the formula for the saving is wrong.
- **Expecting the best tour.** The result depends on the starting tour and on the order in
  which pairs are tried.

## In practice

2-opt is rarely used from a random start. A quick method builds a reasonable tour first,
for example by always going to the nearest unvisited city, and 2-opt then removes the
crossings and detours it left. On random cities in the plane the result is typically
around five percent longer than the best tour.

For large inputs, each city is only paired with its few nearest neighbours, which avoids
the `n²` sweep. Stronger methods extend the idea: Or-opt moves a short stretch elsewhere,
3-opt exchanges three edges, and Lin–Kernighan chains exchanges of varying depth. To leave
a local optimum, the search is restarted from a slightly scrambled tour or run inside
simulated annealing. Vehicle-routing software uses these moves on real delivery plans.

**Three clusters, visited in the wrong order** is the kind of input where it pays off most:
eight exchanges take the tour from 96.45 to 53.08, which is the shortest possible.
