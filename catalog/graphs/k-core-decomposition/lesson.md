## The idea

How central is a node in a network? Counting its neighbours is a start, but a node can
have many neighbours that are themselves barely connected. The **k-core** asks a sturdier
question: what is left of the graph if we keep removing nodes with fewer than k neighbours
until every remaining node has at least k neighbours *among the remaining nodes*?

The cores nest: the 1-core contains the 2-core, which contains the 3-core, and so on. A
node's **core number** is the largest k whose core still contains it.

The algorithm peels the graph layer by layer. The number beside each node is its degree in
what is left.

- For k = 1, 2, 3, … (`k` on screen), every remaining node with degree below k joins the
  `peel` queue (yellow, "To peel").
- Taking a node from the queue removes it (blue, "Peeled"): its core number is k − 1,
  written in the `cores` table, and its edges to the remaining nodes go grey. Each
  neighbour loses one from its degree, and a neighbour that drops below k joins the queue
  too.
- When the queue is empty, what remains is the k-core. Go on with the next k until nothing
  remains.

At the end the innermost core, the nodes with the largest core number, is marked.

## Why it works

Removing a node can only lower the degrees of the others, never raise them. So a node with
fewer than k neighbours among the remaining nodes can never belong to the k-core: whatever
else is removed, it will not gain neighbours. Removing it is always safe, and the order of
removal does not matter. When no node with degree below k is left, every remaining node has
at least k remaining neighbours, which is exactly the definition of the k-core, and it is the
largest such set because only nodes that could not belong were removed.

The queue matters because one removal can set off another. In **One removal sets off the
next**, the chain E, F, G, H hangs off the clique. At k = 2 only H, the end of the
chain, has degree 1. Removing it drops G to 1, removing G drops F to 1, and the chain
unravels one node at a time until E, which still has B and C, stops it. E goes at k = 3,
and the four nodes of the clique, each with three neighbours inside it, are the 3-core.

**A 3-core inside a 2-core inside a 1-core** shows all the layers: the lone node K has core
number 0, the tail H, I and the leaf J have 1, the ring through E, F and G has 2, and the
clique A, B, C, D has 3.

## Cost

Every node is removed once, and every edge is looked at when its first end is removed:
`O(V + E)` for the peeling itself. This version also scans all nodes at the start of each
round, which adds `O(V)` per value of k, so its total is **O(K · V + E)** where K is the
largest core number. The Batagelj-Zaversnik algorithm removes that term by keeping the nodes
in buckets by current degree (a bucket queue, as in Dial's algorithm) and always peeling
from the lowest non-empty bucket, which gives **O(V + E)**. The degrees, flags and core
numbers take `O(V)` space.

## Pitfalls

- **Degree is not core number.** **A hub with many neighbours but a low core** has a hub
  H with six neighbours, but they are leaves; once they are peeled at k = 2, H has one
  neighbour left and goes too. Its core number is 1, lower than the triangle X, Y, Z, whose
  nodes have only two or three neighbours each.
- **Counting removed neighbours.** The degree that matters is the degree among the
  remaining nodes. Forgetting to decrease it after a removal gives the wrong cores.
- **Queueing a node twice.** A node can drop below k more than once as neighbours go; it
  must be queued only the first time.
- **Stopping at the first empty round.** A round in which nothing is peeled still means
  the next k must be tried.

## In practice

k-cores are one of the cheapest measures of how embedded a node is in a network. They are
used to find the tightly knit centre of social and collaboration networks, to rank
spreaders in epidemic models (high-core nodes spread further than high-degree ones), to
prune graphs before expensive algorithms (a clique of size k + 1 lies inside the k-core),
and to order nodes for graph colouring: the degeneracy order produced by peeling colours
any graph with at most K + 1 colours. NetworkX provides `core_number` and `k_core`.
