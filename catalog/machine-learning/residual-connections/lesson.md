## The idea

A deep network is a long chain of layers, and training it means sending an error signal
back down the whole chain (`machine-learning/reverse-mode-autodiff`). In a **plain**
network each layer replaces the signal it receives: h ← f(h). A **residual connection**,
or skip connection, makes each layer add to it instead:

h ← h + f(h)

**Normalisation** is the usual companion: the layer reads a rescaled copy of the signal,
here h divided by its root-mean-square size, so that what it reads always has size 1:

h ← h + f(h / rms(h))

This topic trains the same network three ways. It has one input, twelve layers of four
ReLU units and one output, and is asked to fit sixteen points of the curve sin(πx) by
gradient descent with momentum. The three deep inputs start from the same random weights
(same seed) and differ only in the wiring and, for one of them, the learning rate.

On screen the **fit** plane shows the sixteen points and the network's current curve, and
the **loss** chart the mean squared error, with a level line at 0.02: a loss under it
counts here as having fitted the curve. The bars, **error signal per layer**, are the
point of the page: for each layer, the average size of the loss's slope arriving at that
layer's units, as a percentage of the largest bar. A layer with a short bar is told
almost nothing about how to change. The variable **signal after the last layer, % of the
first** measures the forward direction before training: how large the signal leaving
layer twelve is compared with the signal entering layer one.

Everything shown is computed by the code on screen: a real, very small network, trained
by backpropagation written out by hand (`machine-learning/multilayer-perceptron` is the
two-layer version).

## Why it works

In a plain network the error signal reaching a layer has been multiplied by the weights
of every layer after it and cut off wherever a ReLU was switched off. If each of those
steps shrinks it a little, twelve of them shrink it a great deal. The forward signal
shrinks the same way.

With a skip connection the signal leaving a layer is the signal entering it plus a
correction. On the way back the same is true of the error: it passes straight down the
skip path and each layer adds its own share. No layer can block it, because the path
around every layer has slope exactly 1.

The cost is that nothing shrinks the signal either. Every layer adds to what it reads, so
the signal, and the error coming back, can grow from layer to layer, and a learning rate
that suits one layer overshoots another. Normalisation removes that: a layer that reads
h / rms(h) responds the same way whether h is large or small.

**Plain, twelve layers: the error signal fades and the loss stalls.** Before training
the signal leaving the last layer is under 0.5% of the signal entering the first. The
bars read 100, 49, 32, 20, 8 from the output end and fall below 0.5% for the three layers
nearest the input. The loss is 0.469 at the start and 0.469 after 400 epochs: the curve
is a flat line.

**Skip connections: the signal arrives, but only a small rate is stable.** Now the
signal grows: it leaves the last layer twelve times larger than it entered the first, and
the starting loss is 113. At epoch 20 the bars read 100% nearest the input and 3% nearest
the output: the early layers get the largest signal, the reverse of the plain network.
The loss falls to 0.003 and the curve is fitted. The rate is 0.001, a tenth of what the
other inputs use; at 0.01 this network's loss passes 10,000 at epoch 5.

**Skip connections with normalisation: trains at the full rate.** The starting loss is
9.6, not 113, and at a rate of 0.01 the loss falls to 0.0004. The final note counts five
of the twelve layers with every unit switched off, the empty bars. In a plain network one
such layer would cut the chain; here the skip connection carries the signal past it.

**Plain, two layers: a shallow network needs none of this.** The same plain wiring with
two layers fits the curve at a rate of 0.01 (loss 0.008). Depth is what the remedies are
for.

## Cost

| Measure | Cost |
|---|---|
| One epoch: n points, depth d, width w | O(n · d · w²) |
| A skip connection | one addition per unit: O(w) per layer, no parameters |
| Normalisation as done here | O(w) per layer, no parameters |
| Memory for backpropagation | O(d · w) per point, plus O(d · w²) weights |

## Pitfalls

- **The starting weights were chosen small.** Their scale is 0.35, where about 0.7 would
  keep a plain network of this width from fading on average. Careful initialisation is
  the older remedy for the same problem, and it helps here but not reliably: at scale
  0.71 and seeds 1 to 6 the plain twelve-layer network fits the curve once, gets part of
  the way three times and stalls twice. At 0.35 it stalls on all six.
- **The un-normalised residual run shown is a good one.** At a rate of 0.001 and seeds 1
  to 6 it fits the curve within 400 epochs only on the seed shown; on four the loss is
  falling but the curve is not yet fitted, and on one the loss still blows up. With
  normalisation, at ten times the rate, all six seeds fit.
- **Skip connections do not make training safe.** They trade a signal that fades for
  one that can grow. Normalisation, small starting weights on the branches, or a small
  rate is needed alongside.
- **Dead layers are hidden, not cured.** Five layers of the third network contribute
  nothing. The network works because it can route around them.
- **A width of four is extreme.** With so few units a layer can easily have all of them
  switched off for every input, which is why the plain network is so fragile here. Wider
  plain networks survive more depth, but the trend is the same.
- **This normalisation is the simplest kind.** It divides by the size of the signal and
  has no learned scale or shift, and it normalises across a layer's units for one input,
  not across a batch.

## In practice

Residual connections were introduced for image networks by He, Zhang, Ren and Sun (2015),
who showed plain networks getting worse beyond a few dozen layers and trained residual
ones of over a hundred; highway networks had proposed a gated version shortly before. Every transformer block is
built this way: attention and the feed-forward layer each add their output to a running
signal, often called the residual stream. Normalisation came from batch normalisation
(Ioffe and Szegedy, 2015) and layer normalisation (Ba, Kiros and Hinton, 2016). Placing
it on the branch's input, as here ("pre-norm"), is what current large models do, because
it leaves the skip path untouched. Its cheapest form, dividing by the root-mean-square as
on this page (with a learned scale added), is in common use.
