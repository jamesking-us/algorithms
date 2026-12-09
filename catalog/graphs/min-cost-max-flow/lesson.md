## The idea

A flow network as in Edmonds-Karp, with one addition: every edge also has a **cost** per unit
of flow, the price of shipping one unit along it. Of all the ways to send the maximum possible
amount from the source to the sink, find the cheapest. Trucks on roads with tolls, data on
links with different prices, workers to jobs: many allocation problems take this form.

The method of **successive shortest paths** changes one thing in Edmonds-Karp. Instead of the
path with the fewest edges, it always sends flow along the *cheapest* path that still has
room, measured by cost. Each path carries as much as its tightest edge allows, and the loop
stops when no path with room is left.

Costs make one detail matter more than before. Going backwards along an edge that carries
flow cancels some of that flow, so it *refunds* the edge's cost: in the residual network a
backward step costs minus the edge's cost. Negative costs rule out Dijkstra's algorithm in its
plain form, so this version finds cheapest paths with **Bellman-Ford**, which handles them.

On screen each edge is labelled with its flow, its capacity and its cost: `2/4 $3` carries 2 of
a possible 4 units at 3 a unit. The number beside each node is its cost from the source in the
current search. Each search pulses along the edges whose use improves some node's cost, and
the numbers settle as Bellman-Ford's passes go round. The cheapest path to the sink then turns
orange, `path cost` and `bottleneck` show what it costs per unit and how much it carries, and
the edges are recoloured: blue if they carry flow with room to spare, grey when full.
`total cost` grows by `path cost` × `bottleneck` each round.

In **The cheapest path is not the shortest**, the direct route S → A → T has two edges but
costs 10 a unit; the first path chosen, S → A → C → T, has three and costs 4. The direct route
is used last, for the one unit that nothing cheaper can carry. In **A cheap first path that is
later undone**, the first path S → A → B → T costs 3 and fills S → A, A → B and B → T. The only
way left to the sink is A → T, and the only way to A is backwards from B along A → B. The note
marks the moment: the second path S → B → A → T costs 3 − 1 + 6 = 8, and it takes all the flow
off A → B. In **The textbook network with prices**, the network of Edmonds-Karp with a price on
every edge, five paths are needed and their costs are 6, 8, 8, 10 and 12.

## Why it works

A flow of a given value is cheapest exactly when the residual network has **no cycle of
negative total cost**. If it had one, sending flow around it would keep every node balanced
and lower the cost; if it has none, any other flow of the same value differs from this one by
a set of cycles in the residual network, none of which saves anything.

Successive shortest paths keeps that condition true after every round. Start with the empty
flow: if the original costs are non-negative, there is no negative cycle. Suppose there is none
before a round, and let d(v) be each node's cheapest cost from the source. Every edge with room
satisfies d(v) ≤ d(u) + cost(u, v), and edges on the cheapest path satisfy it with equality. So
after pushing along that path, the only new residual edges, the reverse ones, also satisfy
d(u) ≤ d(v) − cost(u, v) with equality. Every residual edge then has a **reduced cost**
cost(u, v) + d(u) − d(v) of zero or more, and around any cycle the d terms cancel, so no cycle
is negative. Each flow on the way is the cheapest flow of its value, and the last one is a
maximum flow, as in Edmonds-Karp, because no path with room is left.

The same argument shows why the path costs never decrease from one round to the next, as
`path cost` shows in every input: the distances can only grow once cheaper routes fill up.

## Cost

Each round is one Bellman-Ford search, O(V · E), and each round carries at least one unit, so
with whole-number capacities there are at most F rounds, where F is the value of the maximum
flow: O(F · V · E) in all. That bound depends on the capacities, not just the size of the
network. In practice the number of rounds is far smaller than F.

The standard speed-up keeps the distances d from the last round as **potentials** and uses
the reduced costs, which are never negative. Dijkstra's algorithm then replaces Bellman-Ford,
giving O(F · E log V). Capacity scaling and cost scaling remove the dependence on F, and there
are strongly polynomial algorithms such as minimum-mean cycle cancelling, but successive
shortest paths with potentials is what most people write.

## Pitfalls

- **Forgetting the refund.** A backward step must cost minus the edge's cost. With a
  backward cost of zero, or of plus the cost, the answer is a maximum flow that is not the
  cheapest.
- **Using plain Dijkstra on the residual network.** Backward edges have negative costs, which
  Dijkstra does not allow. Either use Bellman-Ford or switch to reduced costs with potentials.
- **Negative cycles in the input.** If the original costs already contain a negative cycle,
  the empty flow is not cheapest for its value, and the method's invariant fails from the
  start. Cancel such cycles first, or use a cycle-cancelling algorithm.
- **Matrix storage.** As with any flow algorithm, two edges between the same pair of nodes,
  or an edge and its opposite, must keep separate flows and costs.
- **Overflow.** The total cost is a sum of products of flow and cost and can grow quickly.

## In practice

Minimum-cost flow is one of the most general problems that is still solved efficiently.
Shortest paths, maximum flow, the assignment problem (all capacities 1, with the Hungarian
algorithm as a specialised solver) and transportation problems are all special cases, and many
scheduling, routing and matching problems in operations research reduce to it. Its linear
programming formulation has whole-number optimal solutions whenever the capacities are whole
numbers, which is what makes it so useful for discrete problems. Production solvers, such as
the network simplex method in LEMON or OR-Tools' min-cost flow, handle networks with millions of
edges.
