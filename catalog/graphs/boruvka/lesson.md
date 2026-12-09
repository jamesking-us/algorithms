## The idea

Start with every node as a component of its own. In each `round`, every component picks the
cheapest edge that leaves it, and all the picked edges join the tree at once. Components merge,
and the next round does the same with the bigger components, until no edge leaves any of
them.

Within a round each edge is examined once. If it leaves the components at both of its ends,
it is a candidate for both, and it turns yellow while it is the cheapest edge so far for at
least one of them; an edge that loses that place turns back to plain. An edge whose two ends
are already in one component is greyed out and never examined again. At the end of the round
the yellow edges turn blue and join the tree, and `components` and `total weight` follow
along. As in Kruskal's algorithm, a union-find structure answers "which component is this
node in?".

## Why it works

The cheapest edge leaving a component belongs to some minimum spanning tree: take any minimum
spanning tree without it, add it, and the cycle this creates crosses the component's border
a second time along an edge that is no cheaper; swapping that edge out leaves a spanning tree
that is no heavier. This is the same exchange argument that justifies Prim's and Kruskal's
algorithms.

Adding all the picks of a round at once needs one more thing: they must never form a cycle.
That holds when no two edges are compared as equal. Here a tie goes to the edge listed first,
which makes the order strict: going round a cycle of picks, each edge would have to be
cheaper than the one before it, which is impossible. If two components pick the same edge,
it is added only once.

## Cost

Every component merges with at least one other in each round, so the number of components at
least halves and there are at most `log₂ V` rounds. A round examines each remaining edge once,
for `O(E log V)` in all. **A ring: components halve each round** is the slowest case: the
weights are arranged so that the eight components pair up exactly, 8, 4, 2, 1, in three
rounds. In **Weighted network of 10 nodes** the first round already takes six edges, and the
count goes 10, 4, 2, 1.

## Pitfalls

- **Ties.** With equal weights and no tie-break, each component of a triangle can pick a
  different edge and close a cycle. **Equal weights: ties broken by edge order** has many
  equal weights; ties go to the earlier edge, which keeps the same seven edges as Kruskal's
  algorithm, total 10.
- **Adding a shared pick twice.** In the first round of the ring, A–B is the cheapest edge for
  both A and B. Before adding a pick, check that its ends are still in different components.
- **Disconnected graphs.** In **Disconnected graph** the third round finds no edge leaving any
  component and stops: the result is a spanning forest, one tree per piece, total 15.
- **Merging in the middle of a round.** The picks are the cheapest edges of the components as
  they were when the round began. Collect them all first and merge afterwards, as here, so that
  the scan never mixes old and new components.

## In practice

Borůvka's algorithm (1926) is the oldest minimum spanning tree algorithm, devised to plan an
electricity network in Moravia. Its strength is that the components work independently within
a round, which suits parallel and distributed computing: the classic distributed algorithm of
Gallager, Humblet and Spira is built on it. It is also a building block of the expected
linear-time randomized algorithm of Karger, Klein and Tarjan, which runs Borůvka rounds to
shrink the graph. On a single machine Kruskal's algorithm (sort the edges) and Prim's
algorithm (grow one tree with a priority queue) are simpler and just as fast; all three find a
tree of the same total weight, here 26 on the network.
