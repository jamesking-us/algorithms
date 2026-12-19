## The idea

Many optimisation problems are NP-hard: no one knows how to solve them exactly in polynomial time, and
most people expect no one ever will. An **approximation algorithm** gives up on the exact answer and
promises instead that its answer is never worse than a fixed factor of the best one, the
**approximation ratio**, on every input. The promise is proved, not measured. This topic shows three
classic ones, and on these small inputs it also finds the true optimum by brute force so that the ratio
actually achieved can be compared with the one promised.

**Vertex cover** asks for the fewest nodes that touch every edge. The algorithm walks the edges in
order and, whenever it meets an edge with neither end covered yet, puts *both* ends in the cover. On
screen each edge is inspected in turn: a taken edge is marked `Taken edge` and its two ends
join the cover, while an edge already covered by an earlier choice is marked as such. The nodes marked
at the end as `In a smallest cover` are a smallest cover, found by trying every set of nodes.

**Set cover** asks for the fewest sets, from a given family, whose union is every element. Greedy takes,
again and again, the set that covers the most elements not covered yet. The table has a row per set
and a column per element; its last column, `new`, holds each set's count of uncovered elements, redone
every round. The set taken is marked, its elements are marked as covered, and the same elements in the
other rows are greyed out because they no longer count for anyone.

**Christofides' algorithm** builds a travelling-salesman tour through points whose distances obey the
triangle inequality. Step 1 is a minimum spanning tree (Prim, from A). Step 2 finds the points of odd
degree in the tree, which are always an even number, and joins them in pairs as cheaply as possible: a
minimum-weight perfect matching. Tree plus matching gives every point even degree, so step 3 walks an
Euler circuit that uses every edge once (the `Euler tour` list). Step 4 follows that walk but skips any
point already visited, which gives the `tour` list and the final cycle. When the matching uses an edge
that is already in the tree, the edge is labelled "x2" instead of being drawn twice.

What is real and what is a stand-in: the three algorithms are the real ones. The distances in
Christofides are **city-block** (Manhattan) distances on a small grid, chosen because they are whole
numbers and obey the triangle inequality, which is all the algorithm needs; the textbook usually uses
straight-line distances. The minimum matching is found by trying every pairing, which is only feasible
for a handful of odd points; a real implementation uses Edmonds' blossom algorithm, which runs in
polynomial time. The optimum in every input is found by exhaustive search, which is what the
approximation algorithms exist to avoid.

## Why it works

**Vertex cover.** The taken edges share no ends (an edge is taken only if both ends are still free), so
they form a matching. Any cover must contain at least one end of each of them, and a different end for
each, so the optimum has at least as many nodes as there are taken edges. The algorithm takes exactly
two nodes per taken edge, so it is at most twice the optimum. In **Vertex cover: take both ends of every
uncovered edge** it takes 3 edges and 6 nodes while 4 suffice, a ratio of 1.5. In **Vertex cover on
K3,3: exactly twice the optimum** the bound is reached: the 3 taken edges force 6 nodes, and one side
of the bipartite graph, 3 nodes, covers everything.

**Set cover.** Spread the cost of each set taken over the elements it newly covers. When greedy covers
an element, k elements are still uncovered, and the optimal cover handles all of them with OPT sets, so
some set covers at least k / OPT of them; greedy's choice covers at least as many, so the element is
charged at most OPT / k. Summing over the elements of any one optimal set of size s gives at most
1 + 1/2 + ... + 1/s, the harmonic number H(s). Hence greedy is within H(largest set) of the optimum,
about ln n. **Greedy set cover takes three sets where two suffice** is the standard bad case: P covers 8
new elements, more than `top` or `bottom` with 7 each, so greedy takes it, then Q and R to mop up,
while `top` and `bottom` alone were enough. The final note gives the bound, 2.72 for sets of up to 8.

**Christofides.** Let T be the shortest tour. Removing one edge of it leaves a spanning tree, so the
minimum spanning tree weighs at most T. Shortcutting T to visit only the odd points gives a cycle no
longer than T (triangle inequality); its edges split into two perfect matchings of those points, one of
which weighs at most T / 2, so the minimum matching does too. The Euler walk uses every edge once, so it
weighs at most 1.5 T, and skipping repeated points never makes it longer, again by the triangle
inequality. In **Christofides: tree, matching, Euler tour, shortcuts** the tree weighs 29 and the
matching 17; the shortcuts happen to save nothing, so the tour is 46 against a shortest tour of 36, a
ratio of 1.28.

## Cost

The vertex cover pass is O(V + E). Greedy set cover with the counts recomputed each round, as here,
costs O(rounds × total set size); with a bucket queue of counts it runs in time linear in the total set
size. Christofides is dominated by the matching: Edmonds' algorithm takes O(n³) on the odd points, while
the tree (O(n²) with Prim on a dense graph) and the Euler walk (linear in edges) are cheap. The brute
force used here for the optimum and for the matching is exponential, which is why the inputs are tiny.

## Pitfalls

- **Reading the ratio as typical.** The ratio is a worst-case promise. On real inputs these algorithms
  usually do much better, and the inputs here were chosen to show both a typical case and the worst.
- **Taking one end of each edge.** Putting only one end of an uncovered edge into the vertex cover feels
  more economical but has no guarantee at all; on a star it can be far worse than 2.
- **Dropping the triangle inequality.** Christofides' guarantee, and even the shortcut step, need it.
  Without it no polynomial algorithm can promise any constant factor for travelling salesman unless
  P = NP. City-block distances are a metric, so the inputs here are honest; a table of arbitrary
  distances would not be.
- **Brute force as part of the algorithm.** The exhaustive searches on screen only check the answer.
  The minimum matching by brute force stands in for a polynomial algorithm and would not scale.
- **Weighted versions.** Weighted vertex cover needs a different argument (LP rounding or primal-dual)
  to keep the factor 2; the matching trick alone does not work.

## In practice

Approximation algorithms are how NP-hard problems are attacked when a guarantee matters: facility
location, network design, scheduling, and covering problems in testing and monitoring. The bounds shown
here are close to the best possible: vertex cover cannot be approximated within less than about 1.41
unless P = NP (and not within less than 2 under the unique games conjecture), and set cover not within
(1 − ε) ln n.
For metric travelling salesman, Christofides' 1.5 stood from 1976 until Karlin, Klein and Oveis Gharan
improved it by a tiny constant in 2020. In practice tours are built by fast heuristics and then
improved by local search: compare **Nearest-neighbour tour** and **2-opt for TSP**, and **Held-Karp
TSP** for the exact but exponential dynamic programme. The spanning tree step is **Prim**, the walk is an
**Eulerian path**, and the matching step is what **Edmonds blossom matching** does in polynomial time.
