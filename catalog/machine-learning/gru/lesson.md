## The idea

A **gated recurrent unit** (GRU) is a recurrent unit with two gates and no separate memory.
At every step k it reads the input x and its own previous state h, and computes three
numbers, each a weighted sum w_x · x + w_h · (something) + bias with its own three weights:

    r = sigmoid(w_x · x + w_h · h + bias)          reset gate: how much of h the candidate sees, 0 to 1
    z = sigmoid(w_x · x + w_h · h + bias)          update gate: how much of h to keep, 0 to 1
    n = tanh(w_x · x + w_h · (r · h) + bias)       candidate: a possible new state, −1 to 1

    h(k) = z · h(k−1) + (1 − z) · n

This topic runs one cell, with hand-set weights, over a short sequence. On screen the
**weights** table has one row per gate and the columns **w_x**, **w_h** and **bias**. The
**steps** table has one column per step: row x holds the **sequence**, and the rows below fill
in as each step computes reset r, update z, the product r · h that the candidate is allowed
to see, candidate n and hidden h, in that order. Column 0 is the state before the first step,
h = 0. The **state** chart draws h and the update gate z against the step.

## Why it works

The last line is a weighted average: the new state is the old one where z is 1, the candidate
where z is 0, and a blend in between. When z stays near 1 the state is copied forward almost
unchanged, which is what lets information, and the gradient that trains the weights, travel
over many steps. This is the same trick as the LSTM's forget gate, with one gate doing the
work of two: the LSTM keeps a fraction f and writes a fraction i, where the GRU keeps z and
writes 1 − z, so keeping and writing can never both be large.

**Remember a pulse: the update gate holds the state** gives the update gate w_x = −12 and
bias 6, so z = sigmoid(−6) = 0.0025 when x = 1 and sigmoid(6) = 0.9975 when x = 0. At step 1
the gate is open and h takes the candidate tanh(4) = 0.999, landing on 0.997. From then on it
is closed and h loses only 0.25% a step: 0.980 after seven more. Compare the LSTM lesson's
first input: the same memory with one fewer gate.

**A half-open update gate: the memory halves every step** sets every update weight to 0, so
z = 1/2 always. Step 1 can only write half of the candidate (h = 0.500), and afterwards each
step averages h with a candidate of 0: 0.25, 0.125, …, 0.004. A leaky unit, as in the LSTM's
third input.

**A closed update gate: the state just follows the input** gives the update gate bias −6, so
z = 0.0025 and h is almost exactly the candidate tanh(4 · x): 0.997, 0.002, −0.997, 0.959, …
for the inputs 1, 0, −1, 0.5, … Nothing is remembered from one step to the next. With z near 0
a GRU is a plain feed-forward unit applied to each input in turn.

**Memory that feeds itself until a −1 closes the reset gate** uses the reset gate. The
candidate is tanh(2 · x + 3 · r · h), so it reads the old state through r, and z is fixed at
1/2. While x is 0 the reset gate is open (0.982) and the state reinforces itself: 0.48, 0.69,
0.83, 0.91. At step 5 the input −1 closes the reset gate (0.018): the candidate no longer sees
the memory, only the −2 from the input, and drops to −0.96; averaged with the old 0.905 it
leaves h = −0.03. After that the same self-reinforcement starts again from the new, negative
value. The reset gate decides when the past is relevant to the next candidate.

## Cost

| Measure | Cost |
|---|---|
| One step, one cell | O(1): three weighted sums of x and h |
| One step, a layer of h cells with input size d | O(h · (h + d)): three matrix-vector products |
| A sequence of T steps | O(T · h · (h + d)), in order |
| Memory for training | O(T · h): the gates and states of every step are kept |

A GRU layer has three quarters of the weights of an LSTM layer of the same size (three sets
instead of four), and one state vector instead of two.

## Pitfalls

- **Which way z points.** Papers differ: some write h = (1 − z) · h + z · n, so that z is the
  fraction *replaced*. Check the convention before reading off weights or initialising a bias.
- **Reset before or after the weights.** Cho et al. apply r to h before multiplying by the
  weights, as here; cuDNN and PyTorch apply it after (r · (W h + b)). The two are not the same
  function, and weights trained for one do not transfer to the other.
- **No separate output gate.** The state is the output. A GRU cannot hold a large memory
  while showing nothing, as an LSTM with a closed output gate can.
- **Bounded state.** h is a blend of its old value and a tanh, so it stays between −1 and 1;
  a GRU cannot count past saturation the way an LSTM's cell state can (the LSTM lesson's
  fourth input).
- **Hand-set weights here.** In real use the weights are learnt by backpropagation through
  time; this topic fixes them so that each gate's role can be seen.

## In practice

Cho and colleagues introduced the GRU in 2014, in the encoder-decoder paper that also
popularised sequence-to-sequence translation. Chung et al. compared it with the LSTM later
that year and found them roughly equal, the GRU being smaller and a little faster; which wins
depends on the task. GRUs are common in speech and time-series models, in recommender systems
that read a session of clicks (GRU4Rec), and on small devices where the saved weights matter.
Like the LSTM, it has been displaced by Transformers for most language work, and its gating
idea continues in recent linear recurrent models such as minGRU and Mamba.
