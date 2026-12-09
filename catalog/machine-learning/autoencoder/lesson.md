## The idea

An **autoencoder** is a network trained to copy its input to its output. That sounds
pointless until the copy has to pass through a **bottleneck**: a middle layer with fewer
neurons than the input has numbers. To reproduce the input from that narrow layer, the
network must invent a short **code** that keeps what matters and drops the rest. The first
half of the network, the **encoder**, maps an input to its code; the second half, the
**decoder**, maps the code back to a reconstruction.

Here the inputs are patterns of n bits, the code is two sigmoid neurons, and the decoder has
n sigmoid outputs, one per bit:

    code_j = sigmoid(Σ_i E[j][i]·x_i + e_j)        out_k = sigmoid(Σ_j D[k][j]·code_j + d_k)

Training is ordinary backpropagation with the pattern as its own target. The loss is the
cross-entropy per bit, so each output's error is simply out_k − x_k. Each code neuron is
blamed by every output it feeds, scaled by the slope of its sigmoid, and every weight moves
against its share of the blame, one pattern at a time, at the **rate** from the input.

On screen the network on the left has the inputs, the two-neuron hidden layer (the code)
and the outputs. The first epoch is shown in full: each pattern lights up the three layers,
the errors appear on the outputs and the code, and the weights change colour and thickness.
Later epochs run unseen; every `every` epochs the weights are redrawn, the **loss** chart gets
a point, and the **codes** plane moves each pattern's point to where the two code neurons
put it: code 1 across, code 2 up, both between 0 and 1. At the end each pattern is pushed
through the trained network once more, its reconstruction fills a row of the
**reconstruction** table, and its point is marked *Reconstructed* if every output is on the
right side of 1/2.

## Why it works

Each output neuron draws a straight line across the code square: on one side its sigmoid
says "bit on", on the other "bit off". So the code of a pattern must lie on the "on" side of
the lines for its own 1-bits and on the "off" side of all the others. Gradient descent pushes
the codes and the lines until that holds, and then keeps pushing the codes outwards so the
sigmoids become more confident.

In **Four one-hot patterns: a 2-bit code at the corners** there are four patterns and four
corners of the square. The codes end at (0.01, 0.01), (0.99, 0.99), (0.01, 0.98) and
(0.99, 0.01): the network has rediscovered a 2-bit binary code, though which pattern gets
which corner is decided by the random starting weights (**seed**). The loss falls from 0.61
before training to 0.17 after 50 epochs and 0.0056 after 1000.

**Two independent halves: one code neuron for each** uses the patterns 1010, 1001, 0110 and
0101. The first two bits are either 10 or 01, and so are the last two, independently. The
codes end with code 1 near 0 for the patterns starting 10 and near 1 for those starting 01,
and code 2 near 1 for the patterns ending 10 and near 0 for those ending 01: each code neuron
has taken one half. Because this code matches how the data was made, it is learnt faster:
0.063 after 50 epochs, 0.0025 after 1000.

**Eight patterns crowd round the edge of the code square** asks two neurons to carry eight
one-hot patterns, more than two bits can name. It still works, because the code values are
not bits: any point in the square is allowed. Each pattern needs a point that its own
output's line can cut off from the other seven, which means every code has to sit on the
outside of the group. The eight points end spread round the edge of the square, each within
0.11 of a side. This is a harder fit: the loss is 0.18 after 100 epochs, climbs from 0.089
back to 0.100 between epochs 600 and 700, when the codes of 00100000 and 00001000 jump along
their edges (code 2 from 0.42 to 0.58 and from 0.29 to 0.47) and later slide back, and is
0.051 after 1500. All eight patterns are reconstructed.

## Cost

| Measure | Cost |
|---|---|
| One pattern, forward and backward | O(n · k): n inputs, k code neurons, n outputs |
| One epoch | O(P · n · k) for P patterns |
| Memory | O(n · k) weights |

Here k = 2. Real autoencoders have several layers on each side, so the cost is that of
training any network of the same size twice as deep as its encoder.

## Pitfalls

- **The bottleneck is the point.** With as many code neurons as inputs the network can learn
  the identity and the code tells you nothing. Narrow layers, noise added to the input
  (denoising autoencoders) or a penalty on the code are what force a useful code.
- **Codes are not unique.** Swapping the two code neurons, or the corners, gives an equally
  good network. A different **seed** gives a different but equivalent code, so the axes of
  the codes plane have no fixed meaning.
- **Plateaus.** In the eight-pattern input the loss rises for a while: per-pattern updates
  are noisy, and when the codes are crowded a step that helps one pattern can hurt its
  neighbours on the edge. A smaller **rate** smooths this but takes longer.
- **Random starting weights.** The weights start between −1 and 1 from the seeded generator;
  if they all started equal, both code neurons would receive the same blame and stay equal.
- **Reconstruction error is not quality.** A network can reconstruct its training patterns
  perfectly and still give a code with no useful structure for new inputs.

## In practice

Autoencoders compress data, remove noise, and learn features without labels. A linear
autoencoder with squared error learns the same subspace as principal component analysis;
the non-linear ones can fold that subspace into curves. **Variational autoencoders** (2013)
make the code a probability distribution so that new inputs can be generated from it, and
the image generators of the 2020s (latent diffusion models) work inside the code space of a
large autoencoder. The reconstruction error is also a common anomaly detector: inputs unlike
the training data reconstruct badly.
