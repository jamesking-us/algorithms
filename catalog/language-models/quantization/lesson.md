## The idea

A trained model is a long list of real numbers, its weights, each normally stored as a
32-bit float. **Quantization** stores each weight in fewer bits. The model takes less
memory and its arithmetic gets cheaper, and in exchange every weight is slightly wrong.

The usual scheme maps real values to whole numbers with two shared constants. For b bits
there are 2^b codes, 0 to 2^b − 1, spread evenly over the range of the weights:

- **scale** = (largest − smallest) / (2^b − 1), the real distance between two neighbouring
  codes;
- **zero point** = round(−smallest / scale), the code that stands for 0.0;
- to store a weight: code = round(w / scale) + zero point, kept inside 0 … 2^b − 1;
- to use it: value = (code − zero point) × scale.

The range is first widened to include 0.0 if it does not, so that zero has an exact code.

Everything on screen is the real mechanism; no part of it is a stand-in. What is small is
the model: eight weights with made-up values and one output, the weighted sum of eight
inputs. The *weights* table shows the float weights and, for 8, 4 and 2 bits in turn, a
row of codes and a row of the values the codes stand for. The chart plots each weight's
absolute error for each width. The *outputs* table runs four test inputs through the
float weights and through each quantized set, and marks an output whose sign changed.
Variables shows the scale, the zero point, the largest error and the memory used.

## Why it works

Rounding to the nearest code moves a weight by at most half the distance between codes,
so every error is at most scale / 2. One bit fewer halves the number of codes, roughly
doubles the scale and so doubles the worst error. In **Weights spread evenly: 8, 4 and 2
bits** the scale goes 0.0073, 0.12, 0.62 and the largest error 0.0025, 0.057, 0.30, while
memory falls from 256 bits to 64, 32 and 16.

Whether that matters depends on what the weights are used for. The output is a sum of
weight × input, so its error is the sum of the weights' errors times the inputs: small and
partly cancelling at 8 bits. At 2 bits only four values exist (−0.62, 0, 0.62 and 1.23),
and the fourth test output moves from 0.15 to −0.62. A classifier that reads the sign of
that output has changed its answer.

The zero point is what lets the codes cover a range that is not centred on zero. In **A
lopsided range: the zero point moves off-centre** the weights run from −0.15 to 0.9, and
at 8 bits zero is code 36, not the middle code. Without a zero point the codes would have
to cover −0.9 to 0.9, and four in ten of them would stand for values no weight has.

## Cost

| Measure | Cost |
|---|---|
| Choosing scale and zero point | O(n): one pass for the smallest and largest weight |
| Quantizing or restoring n weights | O(n) |
| Memory | n · b bits, plus one scale and one zero point per group of weights |
| Worst error per weight | scale / 2 = range / (2 · (2^b − 1)) |

Going from 32-bit floats to 8-bit codes divides the memory by 4, to 4-bit codes by 8.

## Pitfalls

- **Outliers stretch the range.** In **One large weight stretches the range and flattens
  the rest** a single weight of 4.0 sets the scale for everything. At 8 bits the largest
  error is three times that of the evenly spread weights; at 4 bits three of the seven
  small weights become exactly 0; at 2 bits all seven do, and the model is one weight.
  Remedies are clipping the range and accepting a large error on the outlier, or using a
  separate scale for each row or channel of a weight matrix.
- **Zero should stay zero.** Many weights and inputs are exactly 0. If 0.0 fell between
  two codes, every one of them would pick up an error. That is why the range is widened to
  include zero and the zero point is a whole number.
- **Errors meet at decision points.** Average error says little about a single output
  close to a threshold. The marked cells are outputs whose sign flipped although every
  weight moved by less than the scale.
- **Errors add up through layers.** This model has one layer. In a deep model each layer
  receives the previous layer's errors as well as its own.
- **These numbers are not measurements.** The eight weights were chosen to make the
  effects visible. How much quality a particular model loses at 8 or 4 bits has to be
  measured on that model and its tasks.

## In practice

Quantizing after training to 8 or 4 bits per weight is the standard way to run a large
model on a laptop, a phone or one graphics card instead of several, and to make it faster
where memory traffic is the bottleneck. Production schemes refine the idea shown here:
one scale per channel or per small block of weights, ranges clipped to ignore outliers,
codes that are not evenly spaced, and sometimes a short round of further training with
the rounding in the loop. Quantized model files record the bit width and the scales next
to the codes.
