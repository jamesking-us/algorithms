## The idea

A **recurrent network** reads a sequence one item at a time and keeps a **hidden state**, a
short list of numbers that it carries from each step to the next. The state is its memory:
the output at step t can depend on everything read so far. This topic uses the simplest
kind, the **Elman network**:

    h(t) = tanh(Wx·x(t) + Wh·h(t−1) + bh)        y(t) = v·h(t) + c

with h(0) = 0. The same weights are used at every step; only the state changes.

Training is **backpropagation through time** (BPTT). Run the network forward over the whole
sequence, keeping every state. Then walk the steps backwards: each output's error blames the
state that produced it, and that blame flows through Wh to the state one step earlier, and
so on, adding up the slope of every weight along the way. Finally every weight moves against
its average slope. **Truncated** BPTT stops the backward flow at the start of each chunk of
`chunk` steps.

On screen the **sequence** table holds the inputs, the targets, and rows for the outputs and
errors; the **hidden state** table has one column per step, starting with the zero state in
column 0. The network picture has the input x and the previous state ("h1 before", ...) on
the left, the new state in the middle and the output y on the right. The first epoch is shown
in full: the forward pass lights the network up step by step and fills the state table, and
the backward pass walks the steps in reverse, writing each error and showing the blame on
every layer. Later epochs run without being shown; the **loss** chart (half the mean squared
error) and the weights are updated every few epochs. A last forward pass fills the output
and error rows, and marks each output as done if it is within 0.25 of its target.

## Why it works

All four inputs feed the network the same sequence of +1 and −1, and ask for an earlier
input back. The only way to give it is to have stored it in the state. In **Repeat the
previous input** the target at step t is the input at step t − 1. The output at step t can
only be right if h(t − 1) recorded x(t − 1) and h(t) passed it on, and BPTT finds that out:
the error at step t blames h(t), the blame reaches h(t − 1) through Wh, and from there it
reaches Wx, the weight that decides what gets stored. The loss falls from 0.43 to 0.006 by
epoch 30 and to nearly 0 by the end; all eight outputs are marked done.

**Repeat the input from two steps back** needs the memory to last two steps, and uses three
hidden neurons. The blame now has to travel back two steps to reach the moment the input was
read, and full BPTT lets it: the loss is below 0.0001 by epoch 45.

**Two steps back, blame cut every two steps: it cannot learn** is the same task with a chunk
of 2. The blame from any output now travels back at most one step before it is cut off, so
nothing ever tells the network to store an input for two steps. The loss never falls below
0.31 in 300 epochs, and six of the eight outputs end up marked wrong. Near epoch 135 it even
jumps up to 0.47: truncated slopes are not the slopes of the loss on the chart, so a step
along them can make that loss worse. **Blame never passed back
in time: no memory is learnt** is the one-step task with a chunk of 1. The network can still
make use of whatever the state happens to hold, so the loss drops quickly from 0.43 to about
0.2, but it is never taught to store anything: it wanders between 0.16 and 0.25 and ends at
0.22, with five outputs wrong. The number of steps the blame
may travel is the longest dependency the network can learn.

## Cost

| Measure | Cost |
|---|---|
| Forward pass | O(T · h²): at each of T steps, h neurons each read h earlier states |
| Backward pass | O(T · h²): the same work in reverse |
| Truncated backward pass | the same O(T · h²), but each blame travels at most `chunk` steps |
| Memory | O(T · h): every state is kept for the backward pass |

T is the length of the sequence and h the number of hidden neurons. The steps of one
sequence must run in order, which is why recurrent networks parallelise poorly on long
sequences.

## Pitfalls

- **Vanishing and exploding gradients.** Each step back multiplies the blame by Wh and by
  the slope of tanh, which is at most 1. Over many steps the product shrinks towards zero or,
  if Wh is large, grows without limit. Plain Elman networks rarely learn dependencies longer
  than ten to twenty steps.
- **Truncation is a hard limit, not an approximation that improves.** As the truncated
  inputs show, a dependency longer than the chunk is not learnt slowly: it is not learnt.
- **Symmetric starting weights stay symmetric.** Weights start as small random numbers
  between −1 and 1, drawn from the seeded generator; if every neuron started equal they
  would all receive the same blame and remain identical.
- **Learning rate.** The update moves each weight by 0.5 times its average slope here. Too
  large a rate makes the loss jump about; recurrent networks usually also clip the gradient.
- **The first target.** Before there is an earlier input to repeat the target is 0, so the
  first output only has to learn the bias.

## In practice

Elman networks are mostly of historical and teaching interest. Their successors, the **LSTM**
(1997) and the **GRU** (2014), add gates that decide what to write to, keep in, and read from
the state; a gated state can carry information for hundreds of steps because the blame can
flow back through the "keep" path without shrinking. For a decade they were the standard for
speech recognition, translation and language modelling. Since 2017 **Transformers**, built
on self-attention, have largely replaced them: attention connects every step to every other
step directly and processes a whole sequence in parallel. Recurrent ideas are returning in
state-space models such as Mamba, which keep a recurrent state but train in parallel. Real
training uses truncated BPTT on long streams, with chunks of tens to hundreds of steps.
