## The idea

A* finds a cheapest route by always expanding the open node with the smallest `f`, the cost
so far plus an **estimate** of the cost still to go. To do that it keeps every open and every
expanded node in memory. IDA* (iterative deepening A*) keeps only the path it is on. It runs a
depth-first search from the source that gives up at any node whose `f` exceeds a `bound`, and
if the goal (pink) was not reached it starts again with a higher bound.

The estimate of each node is in the table under the graph, and the number beside a node is
its `f` in the current round. Orange nodes and blue edges are the path being searched; dark
blue nodes have been searched as far as the bound allows. A node whose `f` is over the bound
turns grey and keeps its number. The smallest of those grey numbers is `next bound`: the
bound for the next round, which starts again from S with a clean slate. `expanded` counts
expansions over all rounds, and the route found is drawn in red with its `route cost`.

## Why it works

Suppose the estimate never overestimates, and the cheapest route costs C. A node on that
route then has `f` at most C, because its cost so far is exact and its estimate is too low or
right. A round with a bound below C cannot reach the goal, since at the goal `f` is the cost of
a whole route; so some node on the cheapest route went over the bound, and the next bound,
the smallest `f` that went over, is still at most C. The first bound is the estimate at the
source, also at most C. So the bound rises step by step without passing C, and the first round
that reaches the goal has bound C and finds a route costing at most C: a cheapest one.

Raising the bound to the smallest `f` that went over, rather than by a fixed step, guarantees
that each round sees at least one new node and that no round overshoots.

## Cost

Each round is a depth-first search, so memory is `O(d)` for a route of d edges. Time depends
on the estimate. In **A perfect estimate** the first bound is already 7 and S, A, D and F are
the only expansions. In **An estimate below the true cost** the bound goes 4, 5, 6, 7 over four
rounds and 11 expansions; in **No estimate at all** it starts at 0 and goes 0, 3, 4, 5, 7, with
15 expansions. Every round repeats the work of the one before, which is cheap when the number
of nodes grows quickly with the bound. When weights are many different fractions, each round
may admit only one new node and the repeated work becomes quadratic.

## Pitfalls

- **An estimate that is too high.** In **An estimate that is sometimes too high** D is
  estimated at 8 when the goal is 3 away. Round 1 rules D out at `f` = 12, round 2 tries C
  before D, and the route found costs 12 instead of 7. A* can go wrong in the same way.
- **Nodes reached by several routes.** There is no record of expanded nodes, so a node is
  searched once for every route to it within the bound: C can be reached through A and
  through B. On a grid, where the number of routes to a cell explodes, IDA* is hopeless
  without a table of positions already seen.
- **Cycles.** The search must not step back onto its own path. Positive weights make a cycle
  push `f` over the bound eventually, but only after a lot of wasted work.
- **No route.** If nothing went over the bound, every route has been tried, and the search
  must stop rather than repeat the same round for ever.

## In practice

IDA* was designed for puzzles such as the 15-puzzle and Rubik's cube, whose states are too
many to store and whose moves cost 1, so the bound takes few values. With a good estimate (a
pattern database that solves part of the puzzle exactly) it solves them optimally in memory
proportional to the solution length. Compare the A* topic in this guide: on a grid, where many
routes lead to every cell, A* with its closed set is far better, and IDA* would revisit cells
along every route. Iterative deepening depth-first search is the special case where every edge
costs 1 and the estimate is 0.
