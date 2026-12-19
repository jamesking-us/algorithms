## The idea

A stored or transmitted bit sometimes flips. A **Hamming code** adds a few check bits to a block of
data so that the receiver can tell not only that a bit flipped but **which one**, and flip it back.
Hamming(7,4) protects four data bits with three parity bits.

Number the seven positions 1 to 7 and write each number in binary, as the `binary` row of the
`codeword` table does. The positions that are powers of two (1, 2 and 4) hold the **parity bits**
p1, p2 and p4; the other four (3, 5, 6 and 7) hold the data bits d1 to d4. Parity bit p covers every
position whose binary number has p in it:

- p1 covers positions 1, 3, 5, 7;
- p2 covers positions 2, 3, 6, 7;
- p4 covers positions 4, 5, 6, 7.

The sender sets each parity bit so that the positions it covers hold an even number of 1s: the
`sent` row. The `received` row is what arrives. The receiver repeats the three counts. Each count
that comes out odd is a failing check, shown as a 1 in the `checks` table. A bit that noise flipped
and a check that fails are both marked **Flipped, or a failing check**. The numbers of the failing checks, added up, are the **syndrome**. The receiver
flips the bit at that position (marked **Corrected** in the `decoded` row) and reads the data from
positions 3, 5, 6 and 7.

## Why it works

Suppose exactly one bit flips, at position e. Check p sees the flip only if it covers e, that is, if
the binary form of e contains p. So the checks that fail are exactly the powers of two that add up
to e. The pattern of failures **is** the binary number of the position. No failures means no flip.

- **data-bit**: bit 5 flips. Position 5 is 101 in binary, so checks 1 and 4 fail and check 2 passes:
  1 + 4 = 5. The decoder flips bit 5 back and recovers 1011.
- **no-error**: every check passes, the syndrome is 0 and the word is accepted as it is.
- **parity-bit**: bit 2, a parity bit, flips. Only check 2 covers it, so the syndrome is 2. The
  parity bits protect themselves by the same rule as the data.
- **two-flips**: bits 3 and 6 flip. Check 1 fails (it covers 3), check 4 fails (it covers 6) and
  check 2 passes, because it covers both flips and two flips keep the count even. The syndrome is
  5, a position that was not hit. The decoder flips bit 5, now three bits are wrong, and it returns
  0101 with no sign of trouble. The caption says so.
- **two-flips-extended**: the same two flips with an eighth bit, p8, the parity of the other seven.
  One flip makes the overall parity odd; two flips leave it even. Here the three checks give a
  non-zero syndrome but `check all` passes, which no single flip can cause. The decoder reports two
  errors and does not guess.

Seen as geometry: any two valid codewords of Hamming(7,4) differ in at least three positions. One
flip leaves the word closer to the codeword that was sent than to any other, so it can be corrected;
two flips can leave it closer to a different one. The eighth bit raises the distance to four, which
is enough to correct one flip **and** detect two.

## Cost

With r parity bits the code covers 2^r - 1 positions, of which 2^r - 1 - r are data: 4 of 7, 11 of
15, 26 of 31, 57 of 63. The overhead for n positions is about log2 n bits, and it shrinks as the
block grows. Encoding and decoding count each position once for every parity bit that covers it,
O(n log n) bit operations, done in hardware as a handful of exclusive-or gates per check with no
loop at all.

The price of the low overhead is the weak guarantee: one error per block. A longer block saves
bits but is more likely to be hit twice.

## Pitfalls

- **Two flips are worse than undetected.** Plain Hamming(7,4) turns a two-bit error into a three-bit
  error and reports success. If double errors matter, use the extended code.
- **Positions count from 1.** The scheme depends on position numbers having the binary forms shown;
  numbering from 0 breaks the correspondence.
- **Parity bits are not at the end.** They sit at positions 1, 2 and 4, interleaved with the data.
  Layouts that move them to the end are equivalent but need the checks rewritten to match.
- **The extended decoder has four cases, not two.** Syndrome zero or not, overall parity even or
  odd: no error, an error in p8 itself, one correctable error, or two errors.
- **Bursts.** Noise often flips neighbouring bits together. Interleaving several codewords spreads a
  burst so that each codeword sees one flip.

## In practice

Richard Hamming published the code in 1950, after a relay computer that could detect an error but
not repair it kept abandoning his weekend runs. The extended form, single error correction with
double error detection (SECDED), is what error-correcting memory uses: 8 check bits guard each
64-bit word. The same codes were used in early flash memory and in satellite links, and they
survive as the simple inner layer below stronger codes.

Everything on screen is the real code: the bit layout, the three checks and the syndrome are
exactly what a memory controller computes. Only the noise is scripted, so that each input shows one
case. A Hamming code corrects flips at unknown positions, one per block. The
[Reed-Solomon code](../reed-solomon-code/) works on whole symbols and repairs many of them, which
suits bursts and lost packets.
