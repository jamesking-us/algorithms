## The idea

A **graphical model** describes many uncertain quantities at once. Each variable is a node.
Each node has **evidence**: a weight for each of its values, saying what is known about that
variable on its own. Each edge has a small table saying how well each pair of values of its
two ends goes together. The probability of a full assignment is proportional to the product
of all those weights.

The question is the **marginal** of each variable: given everything, how likely is it that
this one is 1? Answering by definition means adding up all `2ⁿ` assignments. **Belief
propagation** gets the same numbers by passing **messages** along the edges.

A message from `i` to `j` is a pair of numbers, one per value of `j`. It says how well each
value of `j` fits everything on `i`'s side of the edge. To compute it, for each value of
`j`: sum, over the values of `i`, the product of `i`'s evidence, the edge's weight for the
pair, and every message `i` has received **except the one from `j`**. A variable's
**belief** is its evidence times all the messages arriving at it, scaled to sum to 1.

In the picture all variables have two values. Each edge is drawn as two arrows, one per
direction, and the label on an arrow is what that message says about the receiver being 1.
The number in a node is its belief of being 1. The table `marginals` compares, per variable,
its own evidence, the belief, and the `exact` marginal found by adding up every assignment.

Everything shown is computed by the code on screen, including the exact answers, which are
feasible only because the models have four to six variables.

## Why it works

On a tree, cutting an edge splits the graph into two parts that affect each other only
through that edge. So everything the far side has to say about `j` can be summarised once,
as a message, and reused. That is the same saving as in dynamic programming: sums are
pushed inside products so that no partial result is computed twice.

Two sweeps are enough. Play **chain**. A is believed to be 1 (evidence 0.9) and E to be 0
(0.3), and neighbours agree with weight 0.8. In the first sweep messages flow towards A,
from the far end: E tells D 0.38, D tells C 0.43, C tells B 0.46, B tells A 0.47. E's
doubt fades with every hop. In the second sweep A sends back out. Now every edge has
carried one message each way, and the beliefs 0.89, 0.705, 0.575, 0.465, 0.345 slide from
A's opinion to E's. The `belief` and `exact` columns agree to every digit shown.

**tree** has branches and one strong piece of evidence, on the leaf D. The message from D
reaches B as 0.86 and A as 0.72, and the second sweep carries it on to the other branch,
weaker with each edge: E 0.716, C 0.586, F 0.535. Again `belief` and `exact` agree.

The exclusion in the rule matters. If `i` included `j`'s own message when writing to `j`,
then `j` would hear its own opinion back and count it again.

## Cost

Each message costs the number of values squared times the sender's degree. A tree with `e`
edges needs `2e` messages: `O(e)` in all, against `2ⁿ` terms for the sum by definition. On
a graph with loops the same `2e` messages are recomputed every round, for as many rounds
`r` as it takes to settle: `O(r · e)`, with no general bound on `r`.

## Pitfalls

- **Loops break the argument.** With a loop, the two sides of an edge are also connected
  the other way round, so a message can travel the loop and come back to its author as if it
  were independent news. Nothing in the update notices. Running the updates anyway, all
  edges at once, round after round, is called **loopy belief propagation**.
- **Sometimes that is nearly right.** **weak-loop** is a square with couplings of 0.6 and
  evidence only on A. The messages settle in 4 rounds, and the table shows A's belief as
  .701 against the exact .700, with the other three rows equal to three digits. Each trip
  round the loop multiplies the echo by a small factor, so it dies out. Read the scale of
  the plot before its shape: the whole height of the chart is 0.001 here.
- **Sometimes it is confidently wrong.** **strong-loop** raises the couplings to 0.9. The
  plot shows A's belief rising in steps of four rounds, the length of the loop: 0.70, 0.82,
  0.85, 0.86. Each step is A's own evidence arriving back and being counted again. It
  settles after 19 rounds at 0.86, and the exact answer is 0.70. The other three variables
  are off as well, by about 0.15. The method reports no warning: it converged.
- **It may not settle at all.** With strong couplings that disagree with each other, the
  messages can oscillate for ever. Damping, which moves each message only part of the way
  to its new value, is the usual remedy, and it gives no guarantee either.
- **Normalise.** Messages are products of many small numbers. Each one is rescaled to sum
  to 1 here; long chains otherwise underflow.
- **What this page leaves out.** Two-valued variables and pairwise tables keep the picture
  readable. Nothing changes in the rule for more values or for factors over three or more
  variables, except the cost, which grows with the size of the largest table.

## In practice

On chains the two sweeps are the forward and backward passes used to train hidden Markov
models in [Baum–Welch](../../machine-learning/baum-welch/), and the
[Kalman filter](../../machine-learning/kalman-filter/) is the forward sweep with Gaussian
messages. Replacing the sum by a maximum gives the most probable assignment in place of the
marginals, which on a chain is [Viterbi](../../dynamic-programming/viterbi/). For graphs
with loops the exact route is to merge variables into clusters until the clusters form a
tree, which costs exponentially in the largest cluster. Loopy propagation is used when that
is too expensive, and its best known success is in decoding error-correcting codes, where
the graphs are large, sparse and have only long loops. When it fails, sampling methods such
as [Metropolis–Hastings](../../machine-learning/metropolis-hastings/) are the alternative.
A [graph neural network](../../machine-learning/graph-neural-network/) has the same shape,
messages along edges combined at nodes, with the fixed rule replaced by a learned one.
