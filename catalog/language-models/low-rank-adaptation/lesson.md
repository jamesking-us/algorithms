## The idea

**Fine-tuning** continues the training of an existing model on new data so that it
behaves differently: a new style, a new task, a new domain. Done directly, it changes
every weight, and the result is a second model as large as the first. **Low-rank
adaptation** (LoRA) gets most of the effect while training a small fraction of the
numbers.

Take one layer of the model, a matrix W with d outputs and k inputs. Full fine-tuning
would replace W by W + ΔW, where ΔW has d · k entries. LoRA assumes that the change that
is needed is simple, in a precise sense: that ΔW has low **rank**, meaning it can be
written as a product B · A of a d × r matrix and an r × k matrix with r small. So:

- W is **frozen**: it is used but never written;
- the layer computes W·x + B·(A·x);
- only B and A are trained, r · (d + k) numbers instead of d · k;
- B starts at zero, so B·A is zero and the adapted layer starts out identical to the
  original; A starts with small random values.

What is real and what is a stand-in: W here is a 4 × 6 matrix of made-up numbers standing
for one layer of a trained model, and the training data are twelve random inputs whose
targets are computed from W plus a *wanted change* given in the input. In real
fine-tuning nobody knows the wanted change; there are only examples. It is shown here so
that the result can be checked. The adapter, its starting values and its training by
gradient descent are the real mechanism.

On screen the matrices *W (frozen)* and *wanted change* stay as they are for the whole
run. *B* and *A* change as training goes on, and *B·A* shows their product, to compare
with the wanted change. The chart is the loss (half the mean squared error). Variables counts the numbers
in W and the numbers trained and, at the end, gives the largest gap between B·A and the
wanted change.

## Why it works

A product B·A with r columns in B can produce any matrix of rank r or less, and nothing
else. If the change the task needs has rank r or less, gradient descent on B and A can
reach it without ever needing the freedom of a full matrix.

In **A rank-1 change, a rank-1 adapter: 10 trained numbers instead of 24** the wanted
change is one column times one row. B is a single column of 4 numbers and A a single row
of 6. After 200 steps B·A agrees with the wanted change to within about 0.02 in every
entry, and the entries of W are exactly what they were.

The slopes follow from the chain rule. With e the error of the layer's output on one
example, the slope for B is e times (A·x) and the slope for A is (Bᵀ·e) times x. Because
B starts at zero, the slope for A is zero on the first step: B moves first, and A starts
to move once B is no longer zero. If both started at zero neither would ever move, which
is why A starts random.

B and A themselves are not unique: doubling B and halving A gives the same product. Only
B·A means anything, so that is what the lesson compares.

## Cost

| Measure | Full fine-tuning | LoRA with rank r |
|---|---|---|
| Numbers trained per layer | d · k | r · (d + k) |
| One training step | O(n · d · k) | O(n · (d · k + r · (d + k))): W is still used, not updated |
| Stored per task | d · k | r · (d + k) |
| Running the adapted layer | O(d · k) | O(d · k) after adding B·A into W once |

At this size the saving is modest, 10 or 20 numbers against 24. It grows with the matrix:
for d = k = 1000 and r = 8, the adapter has 16,000 numbers against 1,000,000.

## Pitfalls

- **Rank too small.** In **A rank-2 change, a rank-1 adapter: the loss stops above zero**
  the wanted change needs two independent directions and the adapter has one. The loss
  falls and then levels off at 0.60; B·A settles on a rank-1 compromise that is off by as
  much as 1.0 in an entry. **The same rank-2 change, a rank-2 adapter: 20 trained
  numbers** fits it.
- **Nobody knows the rank in advance.** Here the wanted change is given, so its rank is
  known. In practice r is chosen by trying values and measuring.
- **The assumption can fail.** A task that needs a change of high rank is not served by a
  small adapter, however long it trains.
- **A scaling factor is left out.** Implementations multiply B·A by a constant divided by
  r, so that changing r does not change the size of the update. This lesson uses 1.
- **Frozen does not mean unused.** Every training step still runs the full matrix W.
  LoRA saves trained numbers and storage, and less of the computing time.
- **The numbers are illustrations.** A 4 × 6 matrix and twelve examples show the
  mechanism. They are not evidence about how well adapters work on real models.

## In practice

Adapters of this kind are the usual way to fine-tune large models on modest hardware. The
base model is loaded once and stays frozen; each task or customer gets its own pair of
small matrices for some of the layers, typically the attention projections, with ranks
from a handful to a few dozen. An adapter file is a small fraction of the size of the
model it adapts, so many can be stored and swapped, and for serving, B·A can be added
into W so that the adapted model runs at the same speed as the original.
