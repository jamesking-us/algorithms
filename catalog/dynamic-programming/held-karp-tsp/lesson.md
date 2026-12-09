## The idea

The **travelling salesman problem** asks for the shortest round trip that starts at one
city, visits every other city once and returns. Trying every order works, but n cities have
(n − 1)! orders. **Held-Karp** finds the same answer with far less work by noticing what a
half-finished trip needs to remember.

Suppose a path has left the start, visited some cities, and now stands at city j. To finish
the trip well, it does not matter in which order those cities were visited. Only two things
matter: **which set** of cities has been visited, and **which city is last**. So the
algorithm solves one small problem for every such pair:

**cost(S, j)** is the length of the shortest path that starts at A, visits exactly the
cities in the set S, and ends at j, where j is in S.

A set of one city has only one path, straight from A. For a larger set, the path must reach
j from some other city i of the set, and before that it was a shortest path through the
rest of the set ending at i:

`cost(S, j) = the smallest, over i in S without j, of cost(S without j, i) + road(i, j)`

Finally the tour is closed: the answer is the smallest `cost(all, j) + road(j, A)`.

On screen the map of cities is above the table. The table has a row for each city other than
A, as the last city, and a column for each set. The sets are in order of size, so the table
fills from left to right. When a cell is filled, each candidate reads one cell of an earlier
column and the road it would add flashes on the map. At the end the walk back through the
table marks one cell per city in orange, the roads of the tour are marked on the map, and
the tour is listed below.

## Why it works

The recurrence is right because a shortest path is made of shortest paths. If the best path
for (S, j) arrives from i, then its earlier part is a path through `S without j` that ends at
i. If that part were not the shortest such path, a shorter one could be swapped in, since
what follows depends only on the set and on i. So nothing is lost by keeping, for each set
and last city, one number.

Follow **Four cities: three possible tours**. The column BC, row C holds 7: the only path
through B and C that ends at C is A, B, C, which is 3 + 4. In the column BCD, the cell for
row B has two candidates. Arriving from C costs the cell for (CD, C), which is 7, plus the
road from C to B, 4: 11. Arriving from D costs the cell for (CD, D), 8, plus 7: 15. The cell
gets 11. Closing the tour from the last column gives 14 by way of B, 18 by way of C and 14
by way of D. The two 14s are the same tour driven in opposite directions.

**Five cities: nearest neighbour goes wrong** shows what the table buys. The greedy rule
"always go to the nearest city not yet visited" starts A, C, E, exactly as the best tour
does. Then B is nearer than D, by 7 to 8, so it goes to B, and it has to come home from D by
the longest road on the map: 30 in all. The best tour, A, C, E, D, B, is 26. Held-Karp never
commits to a choice like that. In the column for the set BCE it keeps the best path ending
at B, and in the column CDE the best path ending at D, and only the last column decides
between them.

**One-way streets: direction matters** has a different length for each direction of every
road. Nothing in the recurrence assumed otherwise: the best tour, A, D, B, C, costs 15, and
the same loop driven the other way costs 24.

## Cost

A set of k cities has k cells, and each is filled from k − 1 candidates.

| Measure | Cost |
|---|---|
| Cells | (n − 1) · 2ⁿ⁻² |
| Time | O(n² · 2ⁿ) |
| Memory | O(n · 2ⁿ) |

| Cities | Orders to try, (n − 1)! | Cells in the table |
|---|---|---|
| 4 | 6 | 12 |
| 5 | 24 | 32 |
| 6 | 120 | 80 |
| 10 | 362,880 | 2,304 |
| 20 | about 1.2 × 10¹⁷ | 4,980,736 |

For four and five cities the table is larger than the list of tours: the method only pays
off as n grows. With five cities the counters show 32 writes and 52 reads. **Six cities: 31
sets, and the trace skips ahead** is the first size where the table wins, with 80 cells. To
keep it watchable, the trace shows the candidates for the sets of one and two cities and
after that only the number written in each cell. The four-city sets are named by the city
they leave out, such as `-F`.

The time is still exponential. Held-Karp makes 20 cities easy and 40 impossible.

## Pitfalls

- **Memory runs out before time does.** The table for 25 cities has 200 million cells, and
  for 30 cities nearly 8 billion.
- **Leaving the start in the sets.** Fix one city as the start and keep it out of every
  set. A tour is a loop, so any start gives the same answer, and trying each start in turn
  multiplies the work by n for nothing.
- **Forgetting the road home.** The table holds paths, not tours. The best path through all
  the cities need not belong to the best tour, so every last city must be tried with its
  road back to the start.
- **Filling a cell too early.** A cell needs cells of smaller sets. Filling by set size is
  safe. So is plain numeric order of the bit patterns, because removing a city from a set
  always gives a smaller number.
- **Not being able to recover the tour.** Either store, for each cell, the city it arrived
  from, or find it again on the way back, as the code here does: the first city whose cell
  plus its road gives exactly the cell's value.
- **Missing roads.** This implementation expects a road between every pair of cities. With
  roads missing, treat their length as infinite and take care that infinity plus a length
  does not overflow.

## In practice

Held and Karp, and independently Bellman, published this in 1962, and no algorithm with a
better worst-case guarantee for the general problem has been found since. It is the right
tool when the number of stops is small: a delivery round of a dozen addresses, the order of
drilling a few holes, a subproblem inside a larger solver.

The idea, a table indexed by a **set** of items and one more small piece of state, is
called dynamic programming over subsets, or bitmask DP, and solves many other problems of
up to about twenty items: assigning tasks to people, ordering jobs with setup times, the
shortest string containing a given set of strings.

Large travelling salesman problems are solved differently. Exact solvers based on linear
programming with cutting planes, such as Concorde, have proved optimal tours through tens of
thousands of cities, and heuristics such as Lin-Kernighan come within a few per cent on
millions. See **Ant colony** for a heuristic you can watch on a map of eight cities.
