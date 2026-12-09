## The idea

Dijkstra's algorithm finds the cheapest path between two nodes. Often the second and third
cheapest are wanted too: a route planner offers alternatives, and a network keeps backup
routes in case a link fails. **Yen's algorithm** finds the `k` cheapest paths that never
visit a node twice, cheapest first.

Every path after the first is a **detour** from a path already found. Take the last path
found and pick a node on it, the **spur node**. Keep the part of the path up to it, the
**root path**, and from the spur node find the cheapest way to the target that

- does not go back through any node of the root path, and
- does not leave the spur node along an edge that a path already found takes after this
  same root.

Root path plus detour is a **candidate**. Every node of the last path, except the target,
serves once as the spur node. All candidates go into one queue ordered by cost, and the
cheapest one becomes the next path.

On screen the target is purple, and the paths found are red. During a spur, the spur node
is pink, the root path is light blue with its nodes in grey, and the edges that may not be
used are grey too. The detour that Dijkstra's algorithm finds is yellow, and a note gives
the candidate it makes. The queue `candidates` holds candidates by number, in order of
cost; the paths found appear as `path 1`, `path 2` and so on.

## Why it works

Suppose the paths found so far are the `j` cheapest. The next cheapest path, whatever it
is, agrees with one of them for a while and then leaves it. Take the found path it agrees
with for longest, and the node where it leaves; that node lies on a found path, with a
root path that the new path shares. The new path leaves along an edge that no found path
with that root takes, and after that it is a loopless path that avoids the root. That is
exactly what the spur from that node looked for, and the cheapest such way is no more
expensive than the new path. So the next cheapest path is always among the candidates.

Only spurs from the newest path need computing each round. The spurs from older paths
were computed when those were found, and their candidates are still in the queue.

In **Six towns, three routes**, the cheapest path from C to H is C-E-F-H, cost 5. Spurs
from its nodes C, E and F give three candidates: C-D-F-H, C-E-G-H and C-E-F-G-H, costing
8, 7 and 8. C-E-G-H, the cheapest, is path 2. Its spurs add one new candidate, C-E-D-F-H
at 8; the spur from C finds C-D-F-H again, which is already in the queue, and from G
there is no way on once G-H is removed. Three candidates now cost 8, and the queue breaks
the tie by number: candidate 1, C-D-F-H, is path 3.

**A grid of roads with a tie** shows the same rule on an undirected map. After A-B-F-G-H
at 8 and A-B-C-D-H at 9, two candidates cost 10, and the one that was offered first wins.
Any order is correct as long as it is fixed.

**Only two loopless paths exist** asks for three paths where there are only two. Every
spur from the second path finds the target cut off, the queue runs empty, and the search
stops early. The edge from C back to A would allow a third path only by visiting A twice.

## Cost

Finding `k` paths takes up to `k · V` spurs, one per node of each path, and each spur runs
Dijkstra's algorithm. With a binary heap that is `O(k · V · (E + V log V))`. The version
here picks the next node by scanning all of them, `O(V²)` per search, which is simpler and
as fast on small dense graphs. Memory is `O(k · V)` for the paths and candidates plus the
graph.

The number of spurs, not their size, dominates in practice. **Six towns, three routes**
runs 6 spurs, and **A grid of roads with a tie** runs 8.

## Pitfalls

- **Allowing loops.** If the root path's nodes are not removed, a detour can return to
  one of them and the "path" visits a node twice. Without that rule the algorithm finds
  walks, not paths, and there may be infinitely many.
- **Removing too few edges.** At the spur node, every found path that shares the root
  must lose its next edge, not just the last path found. Otherwise the spur finds a path
  that is already known.
- **Duplicate candidates.** Different spurs can produce the same candidate, as the spur
  from C does in **Six towns, three routes**. Check before adding one to the queue.
- **Undirected graphs.** It is enough to remove an edge in the direction the found path
  uses it, away from the spur node. The other direction leads back into the spur node,
  where the detour starts, so it can never be part of the cheapest detour.
- **Negative edges.** Each spur runs Dijkstra's algorithm, which needs non-negative costs.
- **Restoring the graph.** Removed nodes and edges must be put back after every spur.

## In practice

Yen published the algorithm in 1971, and it is still the standard way to list alternative
loopless routes. Route planners use it, often with a rule that discards candidates too
similar to a path already found. Network engineers use it to precompute backup paths for
traffic engineering, for example in MPLS networks, and transport models use it to spread
traffic over several reasonable routes.

Improvements keep the idea and cut the work per spur: Lawler's refinement avoids repeating
spurs, and later methods reuse a single shortest-path tree to the target so that each spur
is cheap. If loops are allowed, Eppstein's algorithm lists the `k` cheapest walks much
faster.

Compare this topic with Dijkstra's algorithm, which is the single search inside every spur.
