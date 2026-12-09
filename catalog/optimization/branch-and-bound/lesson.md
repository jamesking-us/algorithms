## The idea

A knapsack holds a limited weight. Each item has a weight and a value, and you may take it or
leave it. Which items give the most value? Trying every subset means 2ⁿ packings.
**Branch and bound** searches the same tree of take-or-skip choices, but it skips a whole
branch whenever it can prove the branch holds nothing better than the best packing found so
far.

Two ingredients do that:

- The **incumbent**: the most valuable packing found so far. Every node of the tree is a
  packing that fits, so the incumbent improves as the search goes down.
- A **bound**: an upper limit on the value of any packing below a node. If the bound is no
  more than the incumbent, the branch is **pruned**.

On screen the **items** table lists the items sorted by value per unit of weight, with the
item being decided highlighted. The search tree grows depth first. A node labelled **+C 25**
took item C and holds value 25; **−C 0** skipped it; **+A over** would break the weight limit
and is drawn only to show the branch does not exist. The small **≤** number beside a node is
its bound. Pruned nodes are grey, and at the end the path to the best packing is
highlighted.

## Why it works

The bound comes from the **fractional knapsack**, where you may take part of an item. With
items sorted by value per weight, the best fractional packing is greedy: take whole items in
order while they fit, then a fraction of the first one that does not. Allowing fractions can
only help, so no real packing below the node can beat it. Values here are whole numbers, so
the bound is rounded down.

Sorting by value per weight also makes the search find good packings early: the take branch
comes first and follows the greedy order, so the incumbent is strong before most bounds are
checked.

**Greedy by value per weight falls short** has capacity 11. Greedy takes C, B and F (weight 9,
value 71) and then nothing else fits. The search reaches that packing first, at node **+F 71**,
and the leaf below it confirms nothing can be added. Back up at **−B 25** the bound is 76, so
skipping B might still pay, and it does: C, F and D weigh 11 and are worth 76, the optimum.
That node's bound equals its own value, so nothing more fits below it and the search goes no
deeper. Four branches are pruned, and 17 of the 127 possible nodes are created.

**Strong bounds: most of the tree is pruned** has one item, B, worth far more per unit than
the rest. The search finds B, D and E, value 45, at the fifth node it creates. From then on
the incumbent is the optimum, and every other branch has a bound of at most 43. Four prunes
settle the matter after only 13 of the 63 possible nodes.

**Similar ratios: weak bounds, a bigger tree** has six items all worth about 3 per unit of
weight. The fractional bound is then close to the value of many different packings, so it
rarely rules a branch out. The root's bound is 59 and the optimum 58. The incumbent climbs
through 47, 53 and 56 before reaching 58, and every bound along the way is 58 or 59, so
nothing can be pruned until the end. The tree reaches 31 nodes, and the four prunes that
finally come are by a margin of at most one.

## Cost

| Measure | Cost |
|---|---|
| Nodes, worst case | 2ⁿ⁺¹ − 1, the whole tree |
| Work per node | O(n) to compute the bound |
| Sorting | O(n log n), once (an insertion sort here, O(n²), for small n) |
| Memory | O(n): the path of the depth-first search |

The worst case is exponential, as it must be for an NP-hard problem. How much of the tree is
visited depends entirely on how tight the bound is and how early a good incumbent appears.

## Pitfalls

- **A bound that is not an upper bound.** Prune with an optimistic estimate that can be too
  low and you may cut away the optimum.
- **Weak bounds.** As in the similar-ratios input, a bound that is valid but loose prunes
  almost nothing.
- **Exploring in a poor order.** A bad first incumbent means few early prunes.
- **Rounding the wrong way.** Rounding the bound down is safe only because values are whole
  numbers; with real values, keep the fraction.
- **Comparing ratios with division.** Sorting by `value / weight` in floating point can tie
  or misorder equal ratios; comparing `v₁·w₂` with `v₂·w₁` is exact.

## In practice

Branch and bound is how integer programming solvers such as CPLEX, Gurobi and CBC work: the
bound at each node comes from the linear-programming relaxation (see the simplex method), the
branches fix a variable, and cutting planes tighten the bound. The same pattern solves the
travelling salesman problem with bounds from spanning trees, and job-shop scheduling. For the
knapsack specifically, dynamic programming over the capacity is often faster when the
capacity is small.
