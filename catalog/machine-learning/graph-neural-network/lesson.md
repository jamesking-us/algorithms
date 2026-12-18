## The idea

A **graph neural network** computes something about every node of a graph from the node's
own features and the graph around it. It does so by **message passing**: in each round
every node collects its neighbours' states, combines them with its own, and takes the
result as its new state.

One round, for every node v at once:

1. **Aggregate.** The message is the mean of the neighbours' states.
2. **Update.** new state = tanh(w_self · own state + w_neighbours · message + bias).

The same three weights are used at every node, which is what lets one small network handle
a graph of any size and shape. All nodes read the states of the previous round; none sees
a neighbour's new state early. After the last round a **readout** turns each state into an
answer. Here each state is a single number, and the readout is its sign: above the
**margin** is class A, below minus the margin is class B, and anything between is
undecided.

On screen the badge beside each node is its state and the node's colour is what the
readout would say now. In the first **detail** rounds each edge lights up as a node reads
a neighbour; later rounds show only the new states. The chart follows the largest and the
smallest state, and **spread** is their difference. At the end **correct** counts the
nodes whose label matches the **truth** in the input.

**What is real and what is a stand-in.** The aggregation, the update and the readout are
the real mechanism. The weights are given in the input (0.2 for the node itself, 0.8 for
the neighbours, no bias) and nothing is trained. A real network gives every node a vector
of numbers, uses weight matrices, and learns them by gradient descent on labelled nodes
(`machine-learning/reverse-mode-autodiff`).

## Why it works

After one round a node's state depends on its neighbours. After two rounds it depends on
their neighbours as well, because the neighbours' states already contain them. In general,
after k rounds a node has seen exactly the nodes within k hops, its **receptive field**.
Stacking rounds lets information travel while every step stays local.

**Two communities: labels spread from three seeded nodes in 3 rounds.** Nodes a to e form
one tightly connected group and f, g, h another, joined by the single edge e–f. Only three
nodes start with a feature: a and b at +1, h at −1. After round 1 the seeds' neighbours
have taken sides (c is 0.38, g is −0.38), while e, whose neighbours were all 0, is still
exactly 0. After three rounds every node in the first group is positive (0.34 down to 0.12
at e, the bridge) and every node in the second is negative: 8 of 8 correct.

**Three rounds on a chain: nothing travels more than three hops.** Eight nodes in a line,
with only a switched on. After three rounds b, c and d have a state, and e, f, g and h are
still exactly 0, not merely small: nothing has reached them. Four nodes are undecided.
However the weights were chosen, a three-round network cannot make h depend on a.

**Eighteen rounds: every state converges and the communities are lost.** The same graph
and weights as the first input, run six times as long. Taking a mean again and again is
smoothing. The negative states of the small group are outweighed by the larger group;
the smallest state crosses zero at round 14, and after 18 rounds all eight states lie
between 0.035 and 0.131. The spread is 0.097, against 0.586 after three rounds, and f, g
and h now carry the other community's label. This is **over-smoothing**.

## Cost

| Measure | Cost |
|---|---|
| One round | O(n + e): every edge is read once in each direction |
| k rounds | O(k · (n + e)) |
| Memory | O(n + e) |

With d numbers per node, a round costs O(e · d) for the messages and O(n · d²) for the
updates. On graphs with millions of nodes each node's neighbours are sampled, because the
k-hop neighbourhood grows very quickly with k.

## Pitfalls

- **Too few rounds: out of reach.** A node cannot use information more than k hops away,
  as the chain shows.
- **Too many rounds: over-smoothing.** States converge and nodes become
  indistinguishable. Practical networks have two to four rounds, and use skip connections
  or normalisation when they need more.
- **The numbers here also shrink.** With these weights each update is a plain average
  passed through tanh, so all states drift slowly towards 0 as well as towards each other.
  That drift belongs to the chosen weights, not to message passing.
- **A mean cannot count.** A node with one neighbour at +1 and a node with ten neighbours
  at +1 receive the same message. Summing instead of averaging keeps the count but lets
  states grow with the degree.
- **Synchronous update.** Updating nodes one at a time, each seeing the others' new
  states, is a different computation and depends on the order.
- **The weights were chosen by hand.** That this graph is labelled correctly after three
  rounds shows how labels can spread, not what training would find.

## In practice

Scarselli and colleagues defined graph neural networks in 2009. Kipf and Welling's graph
convolutional network (2017) made the normalised-mean layer standard, and Gilmer and
colleagues named the general pattern message passing while predicting properties of
molecules. Variants differ in the aggregation: sums, maxima, or attention over the
neighbours (`machine-learning/self-attention` is message passing on a graph in which every
token is everyone's neighbour). They are used where the data are a graph: molecules and
materials, road networks and arrival times, recommendation from who-bought-what, fraud
rings, chip layout, and program analysis over syntax trees and call graphs.
