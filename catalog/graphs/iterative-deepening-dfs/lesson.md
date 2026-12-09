## The idea

Breadth-first search finds a route with the fewest edges, but its queue can hold a whole
layer of the graph at once. Depth-first search needs only the path it is on, but it may run a
long way down the wrong branch and return a long route. Iterative deepening gets the answer of
the first with the memory of the second: run a depth-first search that refuses to go more
than `limit` edges from the source, first with limit 0, then 1, then 2, and so on, until one
of them reaches the target (pink).

Each round starts from scratch. The orange nodes and blue edges are the path the search is on,
which is also what the call stack on the right holds; each call shows the `budget` of edges it
may still use. A node reached with no budget left turns yellow if the limit stopped the search
there, with neighbours still unexplored; nodes that have been fully searched turn dark blue.
The number beside a node counts how often it has been visited over all rounds, and
`visited this round` and `visited in all` keep the totals.

## Why it works

A depth-limited search with limit k visits every node within k edges of the source. The
rounds raise the limit one at a time, so the first round that reaches the target has a limit
equal to the target's distance, and the route it follows, drawn in red, has that many edges:
no shorter route exists, or an earlier round would have found it.

When there is no route the rounds must still stop. A round where nothing turned yellow was
never cut short by the limit, so a deeper round would see nothing new. In **No route to the
target** that happens in the round with limit 4, the length of the longest path out of A, and
the note says so.

## Cost

Visiting the shallow nodes again in every round sounds wasteful but costs little when the
graph branches. In **Binary tree, target at the bottom** the rounds visit 1, 3, 7 and 15
nodes: 26 visits where breadth-first search would make 15. With branching factor b the last
round dominates, and the total is about b / (b − 1) times its size: twice for a binary tree,
less for bushier graphs. Time is `O(b^d)` for a target d edges away.

The memory is the point. Here the call stack never holds more than four calls, while a
breadth-first search of the same tree has all eight leaves in its queue at once. In general
the stack holds `O(d)` frames against the `O(b^d)` nodes of a breadth-first frontier.

## Pitfalls

- **Routes, not nodes.** This search only refuses to revisit nodes on its current path; it has
  no visited set, since keeping one would cost the memory it was meant to save. In a graph with
  cycles a node is visited once for every route to it. In **Network with cycles** the round
  with limit 3 makes 16 visits in a graph of 10 nodes, and D gets visited by way of B and of C.
- **Stopping when there is no route.** Without the check for nodes cut off by the limit, the
  rounds would go on for ever on **No route to the target**.
- **Counting the limit.** Limit 0 visits only the source. Being off by one either skips a
  depth or claims a route one edge too long.

## In practice

Iterative deepening is the standard way to search spaces too large to store, such as game
trees and puzzles where each node is a position generated on the fly; it is how chess programs
use whatever time they have, since the deepest finished round always gives an answer. Pick
**A target close to the source** to see its advantage over plain depth-first search: that
would go down B, C, D, E, F and G before it ever tried H, while the round with limit 2 here finds
I after 11 visits in all. When memory is not the problem, breadth-first search with a visited set is
simpler and visits every node once. IDA* applies the same idea to weighted graphs, with a
bound on cost instead of on edges.
