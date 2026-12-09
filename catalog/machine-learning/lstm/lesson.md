## The idea

A **long short-term memory** (LSTM) cell is a recurrent unit with a separate memory, the
**cell state** c, and three **gates** that decide what happens to it. At every step k the
cell reads the input x and its own previous output h, and computes four numbers, each a
weighted sum w_x · x + w_h · h + bias with its own three weights:

    f = sigmoid(...)    forget gate: how much of the old memory to keep, 0 to 1
    i = sigmoid(...)    input gate: how much of the candidate to write, 0 to 1
    g = tanh(...)       candidate: the value that could be written, −1 to 1
    o = sigmoid(...)    output gate: how much of the memory to show, 0 to 1

    c(k) = f · c(k−1) + i · g        h(k) = o · tanh(c(k))

This topic runs one cell, with hand-set weights, over a short sequence, so that every gate
can be read off. On screen the **weights** table has one row per gate and the columns
**w_x**, **w_h** and **bias**. The **steps** table has one column per step: row x holds the
**sequence**, and the rows below fill in as each step computes forget f, input i, candidate
g, output o, cell c and hidden h, in that order. Column 0 is the state before the first
step, c = h = 0. Each gate reads its three weights from the weights table as it is
computed. The **state** chart draws c and h against the step.

## Why it works

The line c(k) = f · c(k−1) + i · g is the whole trick. The memory is carried forward by a
multiplication with f and nothing else: no squashing function, no matrix. When f is 1 and i
is 0, c is copied unchanged, step after step. In a plain recurrent network the state passes
through tanh and a weight matrix at every step, so it and its gradient shrink or blow up;
the LSTM's cell gives both a path along which they survive.

**Remember a pulse: the forget gate holds the cell state** gives the sequence 1, 0, 0, ...,
0. The forget gate has bias 6, so f = sigmoid(6) = 0.998 at every step. The input gate has
w_x = 8 and bias −4: it is 0.98 when x = 1 and 0.018 when x = 0, and the candidate
tanh(4 · x) is 1 or 0. So step 1 writes c = 0.98, and from then on almost nothing is written
and almost nothing forgotten: after seven more steps c is still 0.964. The output gate is
always 0.98, so h = 0.98 · tanh(c) stays at about 0.74.

**Write, then erase: a −1 closes the forget gate** gives the forget gate w_x = 10 and bias 5:
f = sigmoid(5) = 0.993 while x is 0, and sigmoid(−5) = 0.007 when x = −1. The 1 at step 1 is
stored as before, held at 0.97 for two steps, and the −1 at step 4 wipes it: c drops to
0.006 in one step. The input gate is closed at the same time (sigmoid(−12)), so nothing new
is written. Learning when to reset is as important as learning what to keep.

**A half-open forget gate: the memory halves every step** sets every forget weight to 0, so
f = sigmoid(0) = 1/2. The same pulse is stored, then c goes 0.98, 0.49, 0.25, 0.12, ...,
0.008. This is the memory of a plain leaky unit: it fades geometrically, and after seven
steps less than 1% remains.

**A counter: the cell state grows while the output saturates** feeds x = 1 at every step
with every w_x and w_h set to 0, so every gate is constant: f = 0.998, i = 0.98, g = tanh(0.55)
= 0.50. Each step adds about 0.49 to c, which climbs to 3.90 after eight steps: the cell
counts. The output h = 0.98 · tanh(c) climbs from 0.45 to 0.98 and stops, because tanh
saturates. The cell state is unbounded; the output that the next layer sees is not.

## Cost

| Measure | Cost |
|---|---|
| One step, one cell | O(1): four weighted sums of x and h |
| One step, a layer of h cells with input size d | O(h · (h + d)): four matrix-vector products |
| A sequence of T steps | O(T · h · (h + d)), in order |
| Memory for training | O(T · h): the gates and states of every step are kept |

An LSTM layer has four times the weights of a plain recurrent layer of the same size.

## Pitfalls

- **Forget-gate bias.** A forget gate that starts near 1/2 forgets half of everything every
  step, as in the third input. Implementations commonly initialise the forget bias to 1 or
  more so that the cell remembers by default until it learns otherwise.
- **Output saturation.** h is at most o · tanh(c) and so between −1 and 1, however large c
  grows, as the counter shows. Information in the size of c beyond about 3 is invisible
  to the output.
- **Gates are soft.** A sigmoid is never exactly 0 or 1: the remembered pulse loses 0.25% a
  step, and over hundreds of steps even f = 0.998 forgets.
- **Sequential.** Each step needs the previous h, so the steps of one sequence cannot run in
  parallel; this, more than accuracy, is why Transformers replaced LSTMs for long texts.
- **Hand-set weights here.** In real use the weights are learnt by backpropagation through
  time; this topic fixes them so that each gate's role can be seen.

## In practice

Hochreiter and Schmidhuber introduced the LSTM in 1997 (the forget gate was added in 2000).
From about 2013 to 2018 it was the standard model for sequences: speech recognition on
phones, Google's neural machine translation, handwriting recognition and language
modelling. The **GRU** (2014) merges the forget and input gates and drops the separate
output, with similar results and fewer weights. Transformers have since taken over most
language tasks, but LSTMs remain common for streaming data, time series and small devices,
where a fixed-size state is an advantage, and the gating idea lives on in recent recurrent
models such as xLSTM and Mamba.
