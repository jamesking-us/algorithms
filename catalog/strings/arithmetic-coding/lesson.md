## The idea

Huffman coding gives every symbol a whole number of bits. Arithmetic coding gives the
whole **message** one number instead, and lets each symbol cost exactly what its
probability says, fractions of a bit included.

The **model** is fixed here: each symbol owns a share of the counts, from `from` to `to`,
out of their total. The coder keeps an **interval** of numbers, drawn as the box on the
**number line**, that starts as everything. For each symbol it splits the interval into
parts in proportion to the counts, keeps the part of the symbol (marked *Chosen symbol*),
and goes on. A symbol with probability `p` shrinks the interval by a factor `p`. At the
end, any number inside the final interval identifies the whole message, and naming a
number in an interval of width `w` takes about `−log₂ w` bits: the sum of `−log₂ p` over
the symbols.

Exact fractions would grow without bound, so this coder works with integer code values
from 0 to 255 and keeps the interval wide by **renormalising**:

- If the interval lies in the lower half (below 128), every number in it starts with bit
  `0`. Send it and double the interval.
- If it lies in the upper half, send `1`, subtract 128 and double.
- If it lies astride the middle but inside 64..191, the next bit is not known yet, but the
  one after it will be its opposite. Zoom in on the middle half and add one to
  `pending`; those bits go out, flipped, right after the next bit that is known.

The last symbol, `!`, marks the end of the message. The **decoder** reads 8 bits as a
`value`, the diamond on the number line, finds the symbol whose part contains it
(`scaled` is the value measured in counts), narrows the interval the same way, and
shifts the next bit into the value whenever the encoder would have sent one.

## Why it works

The encoder and decoder compute the same intervals from the same symbols with the same
integer rounding, so they agree exactly; there is no floating point to drift. The
interval always contains the real number that the bits sent so far, and those still to
come, describe. The bits sent are exactly the leading bits shared by every number in the
interval, so the decoder, which sees those bits plus a few more, can always tell which
part its value lies in.

Renormalising keeps the interval at least a quarter of the code range wide: after the
loop it contains either 64..128 or 128..192. As long as the total of the counts is at
most 64, every symbol gets a part at least one code value wide, so no symbol is lost to
rounding. At the end two more bits (the last `pending` bit and one more) pick a quarter
that lies entirely inside the interval, whatever bits follow.

## Cost

| Input | Symbols | Bits sent | Information content `Σ −log₂ p` |
|---|---|---|---|
| **BACA!: a short message, a fixed model** | 5 | 12 | 10.00 |
| **A likely symbol costs less than a bit** | 8 | 10 | 8.49 |
| **Astride the middle: bits that wait for the next one** | 5 | 12 | 10.42 |

In **BACA!: a short message, a fixed model** each symbol's probability is a power of two, and the bits for each symbol can
be read off: `10` for `B`, `0` for `A`, `110` for `C`, `0` for `A`, `111` for `!`, then
`01` to finish. In **A likely symbol costs less than a bit** each `A` has probability 6/8
and costs 0.415 bits: the six of them send two bits between them, both `0`, and leave the
interval at `0..180`. Huffman would spend at least one bit on each. In **Astride the
middle**, `B` owns 96..159, which straddles 128, so each `B` adds pending bits.

Over a long message the output is within about 2 bits of the information content, plus a
small loss from rounding the counts to integer code values. Coding takes O(1) work per
symbol and per bit with a fixed model: O(n) in all. Finding the symbol in the decoder is
a linear scan of the model here, O(σ); a binary search or a table makes it O(log σ) or
O(1).

## Pitfalls

- **Floating point.** Narrowing with doubles works on a toy, but encoder and decoder must
  round identically, and different compilers or CPUs can disagree. Use integers.
- **Too little precision.** With 8-bit code values this coder needs the counts to total
  at most 64. Real coders use 32 or more bits, and models whose totals are limited to
  match.
- **Forgetting the pending bits.** An interval that stays astride the middle never sends
  a bit; without the third case it shrinks until a symbol gets no code values at all.
- **Knowing where to stop.** The decoder needs an end symbol, as here, or the length of the
  message. Without one it keeps decoding the zeros it reads past the end.
- **Patents.** Arithmetic coding was heavily patented in the 1980s and 1990s, which is why
  JPEG's arithmetic mode was rarely used and bzip2 uses Huffman coding. Those patents have
  expired.

## In practice

With a fixed model, as here, arithmetic coding saves little over Huffman except when one
symbol is very likely. Its strength is **adaptive** and **context** models: the
probabilities can change at every symbol, and the coder uses them at no extra cost. The
binary arithmetic coder CABAC in H.264 and H.265 video, the coders in JPEG 2000, JBIG2
and LZMA (as a range coder), and the PAQ family all work this way. Asymmetric numeral
systems (ANS), used in Zstandard and Apple's LZFSE, reach the same compression with
faster table-driven decoding.
