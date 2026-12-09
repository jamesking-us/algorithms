## The idea

A **community** in a network is a group of nodes with many edges among themselves and few
to the rest: friends who all know each other, pages that link to each other. **Label
propagation** finds communities with a rule simple enough to state in one line: every node
repeatedly takes the label that most of its neighbours carry.

At the start every node has a label of its own, its own number, shown inside it. A
**round** visits all nodes in a random order, shown as `order`. The node being visited
turns orange, counts the labels of its neighbours, and takes the most common one. If
several labels are equally common, it picks one of them at random. Labels spread through
dense groups quickly, because every node in such a group sees mostly the same neighbours.
Between groups there are too few edges for a label to win.

After each round, edges whose two ends now carry the same label turn light blue: they lie
inside a community. The method stops when every node carries a label that is at least as
common among its neighbours as any other. Then each community is given a colour, and
`communities` says how many there are.

## Why it works

In a group where most of a node's edges stay inside the group, a label that has taken hold
of most of the group is the most common label around each of its members, and keeps them.
A label from outside reaches a member through one or two edges, and loses the count.

In **Two tight groups joined by one edge**, each group of four is a clique, and the single
edge between nodes 3 and 4 is the only contact. The first node visited, 4, sees four
different labels and takes one of them at random. From then on that label is ahead in its
group, and within one round each clique carries one label. **Three groups with links
between them** needs two rounds: after the first, the third group still carries two labels
whose counts are close, and the second round settles them.

The method does not optimise anything that can be written down in advance, and the result
depends on the random order. **A chain: no natural groups** and **The same chain, another
random order** run on the same path of seven nodes with different seeds. With one seed the
chain falls into three communities after a single round; with the other, one label wins
the whole chain in three rounds. Both results satisfy the stopping rule. A chain has no
real communities, and label propagation has no way to say so.

## Cost

A round visits every node once and counts the labels of its neighbours, so it costs
`O(V + E)`, with a table or hash map for the counts. The number of rounds is typically
small, five or so even on networks with millions of nodes, and it hardly grows with the
size of the network. That makes label propagation one of the fastest community methods
known: close to linear time overall. Memory is `O(V + E)`.

There is no guarantee that the rounds stop: with the update order and ties left to
chance, labels can oscillate. Implementations cap the number of rounds; here the cap is
10. Updating nodes one at a time, each seeing the labels already changed this round, is
what makes most runs settle; updating all nodes at once from the old labels can make two
halves of a graph swap labels for ever.

## Pitfalls

- **Updating all nodes at once.** On a bipartite graph, every node takes the label of the
  other side, and the two sides keep swapping. Update one node at a time.
- **Always the same order, or always the first label on a tie.** Then the labels of
  low-numbered or early nodes win too often, and one community may swallow the whole
  graph. Shuffle the order every round and break ties at random.
- **Stopping when nothing changed in a round.** With random tie-breaking a node can keep
  switching between two equally common labels. Stop when every node's label is one of the
  most common among its neighbours, as here.
- **Trusting one run.** Different seeds give different communities, as the two chains
  show. Run several times and compare, or combine the results.
- **Reading meaning into the result on graphs without structure.** Label propagation
  always returns some partition, even of a chain or a random graph.

## In practice

Label propagation was proposed by Raghavan, Albert and Kumara in 2007 for very large
networks, where its speed matters more than the quality of each community. It is built
into graph libraries and graph processing systems such as NetworkX, igraph and Spark's
GraphX, because each round is a simple message-passing step that distributes well.

Variants address its weaknesses: some weight the vote by edge weight or by how many
neighbours a label has, some keep a few known labels fixed (semi-supervised labelling), and
some let a node carry several labels so that communities can overlap. When the quality of
the communities matters, the Louvain and Leiden methods, which optimise modularity, are
the usual choice.

Compare this topic with connected components, which also spreads labels through a graph
but stops at nothing short of a missing edge.
