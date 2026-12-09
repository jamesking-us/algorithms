## The idea

A graph is **bipartite** when its nodes fall into two sides and every edge joins one side
to the other: applicants and jobs, students and rooms, tasks and machines. A **matching**
is a set of edges that share no node, so that each node is paired with at most one
partner. The question is how many pairs can be made at once.

On screen the left side is the column of letters and the right side the column of numbers.
An orange edge is in the matching, and a node turns green when it gets its first partner.
A node without a partner is **free**.

Choosing edges greedily gets stuck. In **Two greedy choices undone by one path** a takes 1
and b takes 2, and then c, whose only neighbour is 1, has nowhere to go. The repair is an
**augmenting path**: a path that starts at a free left node, ends at a free right node, and
in between alternates edges outside the matching with edges in it. Here it is
c – 1 – a – 2 – b – 3. Swap the roles of its edges, so that the three outside edges enter
the matching and the two inside edges leave, and the matching has one more pair: c has 1,
a has moved to 2 and b to 3. Nobody lost a partner. Two greedy choices were undone and
three better ones made.

Finding one augmenting path at a time already gives a correct algorithm. Hopcroft and
Karp's improvement is to find many per search. It works in **phases**:

1. A breadth-first search starts from *all* free left nodes at once. It goes to the right
   along edges outside the matching and comes back to the left along matching edges, and
   it numbers the **layers** as it goes: the number beside each node. It stops at the first
   layer that contains a free right node, so the layers hold exactly the shortest
   augmenting paths.
2. A depth-first search then runs from each free left node, stepping only from one layer to
   the next. The edge it tries turns light blue. When it arrives at a free right node, the
   calls return one by one and each flips its part of the path: the old matching edge goes
   back to plain and the new one turns orange. Every node on the path loses its number,
   which takes it out of the layers, so the next search in this phase cannot touch it. A
   search that gets stuck erases the numbers of the nodes it found useless.

`matched` counts the pairs and `phase` the phases. In
**A perfect matching in two phases** the first phase matches a with 1 and c with 3 and
leaves b and d stuck. The second phase finds two augmenting paths in one set of layers,
b – 1 – a – 2 and d – 3 – c – 4, and flips both.

## Why it works

A matching is as large as possible exactly when it has no augmenting path (Berge's
theorem). One direction is the flip described above. For the other, lay a larger matching
over the current one and keep the edges that are in exactly one of the two: what remains is
a collection of paths and cycles that alternate between the two matchings, and since one
matching is larger, some path has more of its edges than of ours. That path is an
augmenting path. So the algorithm may stop when the breadth-first search, which tries
every alternating route from every free left node, reaches no free right node.

The last search also explains the answer. In **Three nodes that share two neighbours** it
starts at d, the one free left node, and reaches 3, c, 2 and b before it runs out. Every
edge from the left nodes it reached leads to a right node it reached, and each of those is
matched to one of the left nodes. So b, c and d have only 2 and 3 to be matched with, and
three nodes cannot fit into two. They turn pink and the note names them. This is **Hall's
theorem** at work: the whole left side can be matched if and only if every set of left
nodes has at least as many neighbours as members. When the matching falls short, the
search hands you a set that breaks the condition.

The phases are what make it fast. Within a phase the paths share no node, so flipping one
does not disturb another. And after a phase, no augmenting path of the old length is left:
the searches removed a maximal set of them, and any new augmenting path must use an edge
that was just flipped, which makes it longer. So the shortest augmenting path grows with
every phase: one edge, then three, then five. **Six and six** shows all three lengths in
its three phases.

## Cost

A phase is one breadth-first search and a set of depth-first searches that visit each edge
at most once, because a node that has been used or found useless is out of the layers for
the rest of the phase. That is O(E) per phase.

There are at most about 2√V phases. After √V phases every augmenting path has more than
√V edges. Compare the current matching with a largest one as in the argument above: the
difference contains one node-disjoint augmenting path for each pair still missing, each
with more than √V nodes, so fewer than √V pairs are missing, and each further phase adds
at least one. The total is **O(E · √V)**.

Finding one path per search (often called Kuhn's algorithm) costs O(V · E). On a graph
with ten thousand nodes a side that is the difference between a hundred phases and ten
thousand searches. On small or sparse inputs the two are close, and the simpler one is
often chosen.

Space is O(V + E): a partner and a layer for each node.

## Pitfalls

- **Flipping the path the wrong way round.** The flip has to run from the free right node
  back to the start, or be recorded and applied afterwards. Changing partners on the way
  down corrupts the matching whenever the search then fails.
- **Letting two paths of one phase share a node.** Then the second flip breaks the first.
  A node must leave the layers as soon as a path uses it.
- **Leaving dead ends in the layers.** A node whose search failed must be removed too.
  Without that, later searches in the phase explore it again and the O(E) bound per phase
  is lost.
- **Stepping to any neighbour.** The depth-first search must go from layer k to layer
  k + 1. Following any edge with a free end still gives a correct matching, but the paths
  are no longer shortest and the bound on the number of phases no longer holds.
- **Running the breadth-first search too far.** It stops at the first layer with a free
  right node. Nodes beyond it get no number and take no part in the phase.
- **Using it on a graph that is not bipartite.** An odd cycle breaks the alternation
  between sides. General graphs need Edmonds' blossom algorithm.

## In practice

Bipartite matching assigns things to things under yes-or-no compatibility: workers to
shifts, reviewers to papers, virtual machines to hosts. Compilers and numerical libraries
use it to permute a sparse matrix so that its diagonal has no zeros.
`scipy.sparse.csgraph.maximum_bipartite_matching` and NetworkX's
`hopcroft_karp_matching` are implementations of this algorithm.

It is a special case of maximum flow: add a source joined to every left node and a sink
joined to every right node, give every edge capacity 1, and Dinic's algorithm performs
the same phases. The **Unit capacities: a matching** input of the Dinic topic is such a
network.

The size of a largest matching also equals the size of a smallest set of nodes that
touches every edge (König's theorem), and the last search yields that set: the left nodes
it did not reach together with the right nodes it did.

When the pairs have costs or preferences the problem changes. The cheapest perfect
matching is the assignment problem, solved by the Hungarian algorithm or by minimum-cost
flow. Matching by ranked preferences is the stable marriage problem, solved by the
Gale-Shapley algorithm.
