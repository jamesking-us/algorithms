## The idea

The **minimum cut** of an undirected graph is the lightest set of edges whose removal splits the nodes
into two non-empty groups. Karger (1993) found a strikingly simple randomised way to find it: pick an
edge at random and **contract** it, merging its two ends into one node; repeat until only two nodes are
left; the edges between those two are a cut. One run finds the minimum cut only with some probability,
but many independent runs, keeping the lightest cut seen, find it with high probability.

On screen nothing is ever deleted; a contraction shows as colour. The edge picked turns into the
`Contracted` colour, its two groups become one, and any edge that now joins two nodes of the same group
greys out (`Inside a group`): it has become a loop on the merged node and can never be part of the cut.
The variable `groups` counts down to 2. Then the two groups are coloured, one as the side of the first
node and the other as the other side, and the edges between them are the cut. The first runs are shown
step by step; after that the runs are only plotted on the `cuts` chart: each run's cut, the best so far
as a step line, and the true minimum as a reference line. At the end the best cut found is drawn again.

The weights are handled the standard way: an edge is picked with probability proportional to its
weight, exactly as if an edge of weight w were w parallel edges of weight 1. The random choice is a point
along the crossing edges' weights laid end to end. The true minimum shown for reference is computed by
trying every split, which only works for these small graphs; it is there to count how many runs
succeeded, and the algorithm itself never looks at it.

## Why it works

Fix one minimum cut C, of weight c. Every node has total edge weight at least c around it (otherwise
that node alone would be a lighter cut), so a graph with m nodes left has total weight at least m c / 2.
The chance that a random contraction picks an edge of C is therefore at most c / (m c / 2) = 2 / m. If
no edge of C is ever contracted, C survives to the end and is exactly what the run returns. The chance
of that is at least

(1 − 2/n)(1 − 2/(n−1)) ⋯ (1 − 2/3) = 2 / (n (n − 1)) = 1 / C(n, 2),

one run in "n choose 2". So C(n, 2) runs all miss with probability at most (1 − 1/C(n,2))^C(n,2) < 1/e,
and C(n, 2) ln n runs all miss with probability below 1/n. The final note gives these numbers for each
input. The same argument shows a graph has at most C(n, 2) minimum cuts.

The bound is pessimistic. In **Two clusters joined by light edges** the two triangles A, B, C and D, E,
F are joined by edges of weight 1 and 2, a cut of 3. Heavy edges are likely to be picked, and the heavy
ones lie inside the clusters, so 14 of 30 runs find the minimum, against a promise of 1 in 15. Run 1
finds it; run 2's last contraction picks A–E, one of the light edges between the clusters, and leaves C
on its own, a cut of 8. In **Stoer and Wagner's example:
the minimum is found in about one run in five** the graph from the Stoer-Wagner paper has a less obvious
cut of weight 4, and 10 of 40 runs find it. In **A ring: every pair of edges is a minimum cut, so every
run succeeds** all 8 edges have weight 1; any two groups left are two arcs of the ring, joined by
exactly two edges, so every run returns a cut of 2. The ring also shows the bound on the number of
minimum cuts is reached: it has C(8, 2) = 28 of them.

## Cost

One run does n − 2 contractions. With a union-find structure over the groups and the edges in random
order (a contraction picks the next edge in the shuffled order that still crosses), a run takes about
O(m α(n)), almost linear; the version on screen recomputes the crossing weight before each pick, O(m) per
contraction, which is simpler to follow. Repeating C(n, 2) ln n times for a high-probability answer
gives O(n² m log n) in all. The Karger-Stein refinement contracts only down to about n / √2 nodes,
then recurses twice on copies, and reaches O(n² log³ n) because the early contractions, which are the
safe ones, are shared.

## Pitfalls

- **One run is not an answer.** A single run usually returns a heavier cut. The guarantee is only for
  the best over many independent runs, and the number needed grows like n².
- **Picking uniformly among nodes or ignoring weights.** The argument needs edges picked with
  probability proportional to weight (or uniformly among parallel unit edges). Picking a random node
  and then a random neighbour does not give the bound.
- **Counting loops.** After a contraction, edges inside a group must never be picked again. Picking one
  merges nothing, so a version that counts it as a contraction stops with more than two groups, and one
  that skips it wastes the pick. Real implementations drop loops as they form, as the greyed edges show.
- **Disconnected graphs.** If no crossing edge is left before two groups remain, the graph is already
  cut apart by weight 0. The code stops there; the groups are then the components.
- **Monte Carlo, not Las Vegas.** Karger's algorithm can return a wrong (too heavy) cut with small
  probability, and nothing in its output says so. Where certainty is needed, use a deterministic method.

## In practice

Randomised contraction is used where graphs are large and a near-certain answer is enough: network
reliability (how many links must fail to disconnect it), clustering by weak links, and as a building
block of faster algorithms. Karger later gave near-linear time minimum cut algorithms based on tree
packings, and recent deterministic algorithms are also near-linear. For a deterministic method on small
and dense graphs see **Stoer-Wagner minimum cut**, which runs on two of the same inputs. The groups on
screen are what **Disjoint set (union-find)** maintains, and an s–t minimum cut, with two nodes fixed,
comes out of a maximum flow, as in **Edmonds-Karp max flow**.
