## The idea

An entropy coder should spend about `log₂(1/p)` bits on a symbol of probability `p`.
Huffman coding cannot go below one whole bit per symbol; arithmetic coding can, by narrowing an
interval. **Asymmetric numeral systems** (ANS) reach the same goal with a single integer, the
**state** `x`, and no interval at all.

Write a number in decimal and append a digit: `x` becomes `10x + d`, and the number has gained
`log₂ 10` bits of information. ANS does the same with a "digit" whose base depends on the symbol.
The **model** gives each symbol a frequency `f` out of a total `M` (here 16), and the **slots** row
lays the symbols out over `M` slots, `f` of them each, starting at `start`. Pushing symbol `s`
onto the state computes

    x' = (x div f) · M + start + (x mod f)

so `x'` is about `x · M / f`: the state grows by `log₂(M/f)` bits, few for a likely symbol, many
for a rare one. Look at `x' mod M`: it is `start + (x mod f)`, always one of the symbol's own
slots, which is where the `slot` pointer lands. That is how the decoder recognises it.

The state would grow without bound, so this coder keeps it between `lower = 2M = 32` and `2·lower`,
six binary digits, shown in **state**. Before pushing a symbol it **renormalises**: while `x` is at
least `4f`, it shifts the lowest bit of the state out onto the **bits** stream, which is exactly
enough to make `x'` land back in range. The stream is a stack: the encoder works through the
**message** from its last symbol to its first, and the decoder pops the symbols off in order,
reading the bits back from the end.

The **decoder** inverts each step. The slot `x mod M` names the symbol (`slots` is a lookup table),
and `x = f · (x div M) + slot − start` undoes the push. While the state is below `lower`, the
decoder shifts the last bit of the stream back in. At the end the state is 32 again, where the
encoder started, and the stream is empty.

The rANS coder on screen is the real algorithm at toy precision. Real coders use a 32- or 64-bit
state, a total of 2¹² or more, and shift out whole bytes or 16-bit words at a time.

## Why it works

Coding is a bijection. For a fixed symbol, `x ↦ (x div f)·M + start + (x mod f)` maps the
numbers `x ≥ 0` one to one onto the numbers whose remainder mod `M` lies in the symbol's slots, so
from `x'` the decoder knows the symbol (from `x' mod M`) and can solve for `x`. Renormalisation is
reversible too, because both sides keep the same invariant: after every push and every pop the
state lies in `[32, 64)`. The encoder shifts bits out exactly when `x ≥ 4f`, which keeps
`x div f` in `{2, 3}` and so `x'` in `[32, 64)`; the decoder, after a pop, lands below 32 exactly
when the encoder had shifted, and reads the same bits back in the opposite order.

Why does it cost `log₂(M/f)` bits? Each push multiplies the state by about `M/f`, and the bits
shifted out are whatever the state cannot hold. In **A skewed model: ANS beats Huffman's whole
bits** the model gives `A` 14 slots of 16. Watch the state as the run of `A`s is pushed:
33, 37, 41, 45, 51: each `A` adds a seventh or so, and only every fourth or fifth `A` pushes a bit
out. `B` and `C` own one slot each and cost 4 bits apiece: 45 becomes 46 after four bits leave.

## Cost

| Input | Symbols | rANS bits | Huffman bits | Information `Σ log₂(M/f)` |
|---|---|---|---|---|
| **A skewed model: ANS beats Huffman's whole bits** | 16 | 15 | 18 | 10.70 |
| **Powers of two: Huffman is already optimal** | 12 | 26 | 21 | 21.00 |
| **A milder skew: a tie** | 16 | 19 | 19 | 14.23 |

The rANS count is the bits shifted out plus the final state, which needs 5 bits because its
leading 1 is always there. Both coders here use the same fixed model; the Huffman code is built
from the model's frequencies (row `Huffman bits`).

The shifted-out bits track the information content closely (10 against 10.70, 21 against 21.00,
14 against 14.23); the 5 bits of final state are the fixed price. With a skewed model, where
Huffman must pay a whole bit for each `A`, ANS wins even on 16 symbols. When every probability
is a power of two, Huffman is already exact and ANS only adds its state. Between the two the
lines cross. Over a long message the state's cost is negligible and rANS comes within a fraction
of a percent of the information content.

Each symbol costs O(1): a division, a multiplication and a few shifts. Decoding a slot is a table
lookup, O(1).

## Pitfalls

- **Encoding backwards.** The state is a stack, so one side must work in reverse: here the
  encoder reads the message from its end. Real coders buffer a block and encode it backwards so the
  decoder can stream forwards.
- **The renormalisation bound.** Shift while `x ≥ (lower / M) · 2 · f`, not while `x ≥ 2·lower`.
  Shifting too little lets the state overflow; too much and the decoder cannot tell when to read.
- **Frequencies that round to zero.** Every symbol that can occur needs at least one slot. Scaling
  real counts to a total of 16 or 4096 must not drop a rare symbol, or it cannot be coded at all.
- **The final state is part of the output.** Forgetting to send it loses the message; real coders
  flush 4 or 8 bytes, so ANS is a poor choice for very short messages.
- **Small totals waste bits.** With `M = 16` a symbol's probability is a multiple of 1/16; a
  symbol that really has probability 0.9 is coded as 14/16 or 15/16. Larger totals model more
  finely.

## In practice

Jarek Duda introduced ANS around 2009–2014. The range variant shown here, **rANS**, and the
table-driven **tANS** (the finite-state-entropy coder) are now in widely used compressors: Zstandard
codes its literals with Huffman and its sequence codes with tANS, LZFSE uses tANS, and several
genome and image formats use rANS. Its appeal over arithmetic coding is speed: decoding needs no
division when `M` is a power of two, several independent states can be interleaved to keep a CPU
busy, and tANS reduces each step to one table lookup.

Compare [arithmetic coding](../arithmetic-coding/), which narrows an interval instead of growing an
integer and reaches the same compression, and [Huffman coding](../../dynamic-programming/huffman-coding/),
whose whole-bit codes it improves on when one symbol dominates.
