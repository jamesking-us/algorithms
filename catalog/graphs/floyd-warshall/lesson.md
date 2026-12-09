## The idea

Dijkstra's algorithm answers "how far is everything from here?". Floyd-Warshall answers the
question for every starting point at once, with three nested loops and a table.

The table `dist` has a row for each node to start from and a column for each node to reach.
It begins with what is known without any stopover: 0 from a node to itself, and the weight
of each edge. A blank cell means no route is known.

Then the nodes take turns as the permitted stopover `k`, the one highlighted in the graph.
For every pair, the algorithm asks one question: is going from `i` to `k` and then from `k`
to `j` shorter than the best route known from `i` to `j`? If so, the cell is rewritten.

Two cells flash for each question, `dist[i][k]` and `dist[k][j]`. If their sum wins,
`dist[i][j]` changes. A row that has no route to `k` is skipped altogether.

## Why it works

After the turns of the first `k` nodes, `dist[i][j]` is the length of the shortest route
from `i` to `j` that stops only at those `k` nodes on the way.

That is true at the start, when no stops are allowed and only direct edges count. Now let
one more node, `k`, have its turn. The best route that may stop at `k` either does not use
it, and is already in the table, or passes through it once. In that case it is a best route
from `i` to `k` followed by a best route from `k` to `j`, neither of which stops at `k`, and
both of those are already in the table too. Row `k` and column `k` do not change during the
turn of `k`, which is why the table can safely be updated in place.

After the last turn every node is allowed as a stop, so the table holds the true shortest
distances. Cells that are still blank have no route at all: in **One-way streets** nothing
leads back to A, and column A stays empty.

## Cost

Three nested loops over the nodes: `O(V³)` time whatever the number of edges, and `O(V²)`
space for the table. Five nodes take at most 125 steps. A thousand nodes take a billion.

For a graph with few edges and no negative weights, running Dijkstra's algorithm from every
node is faster.

## Pitfalls

- **The stopover loop must be the outer one.** With `k` innermost the code looks just as
  plausible and gives wrong answers.
- **Adding to "infinity".** If unreachable is stored as the largest integer, adding a weight
  to it overflows. Here a separate flag says whether a cell holds a route.
- **Negative edges are fine, negative cycles are not.** In **A negative edge** the best way
  from A to B is round through C, 5 − 3 = 2, not the direct edge of 4. But if a cycle has a
  negative total, going round it again is always shorter and no shortest route exists. The
  sign of this is a negative number on the diagonal.
- **Undirected graphs.** A negative edge that can be used in both directions is a negative
  cycle by itself.
- **It gives distances, not routes.** To recover a route, keep a second table that records,
  for each pair, the next node to go to.

## In practice

Floyd-Warshall is the tool for small, dense graphs where every pair matters: distance
tables between a few hundred places, the diameter of a network, or simply whether each node
can reach each other one (Warshall's original version, with true and false in place of
numbers). For large sparse graphs use Dijkstra's algorithm from each node, or Johnson's
algorithm if some weights are negative.
