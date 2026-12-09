## The idea

Move-to-front turns a text into numbers that are small wherever characters repeat. Keep a
list of the **symbols**, here the distinct characters of the input in sorted order. For
each character of the input, walk the list from `head` with the pointer `cur` to find it,
write its position to `output`, and move it to the front of the list.

A character that was just used is at the front, so it costs 0. One used a few characters
ago is near the front and costs a small number. Only a character not seen for a long time
costs much. The output says nothing about which characters were frequent overall; it says
how *recently* each was used.

The **decoder** starts from the same list. It reads a number, takes the symbol at that
position, writes it out and moves it to the front: the same move the encoder made, so both
lists stay equal step by step.

## Why it works

Encoder and decoder start with the same list, and each step changes it in a way that
depends only on the position, which the decoder reads. By induction the two lists are equal
before every step, so the decoder finds the same character the encoder looked up.

MTF does not compress by itself: it writes one number per character. What it does is move
the structure of the text into a form a simple entropy coder can use. A text made of runs,
which is what the **Burrows-Wheeler transform** produces, becomes mostly zeros, and a
Huffman or arithmetic coder then spends well under one bit on each 0.

## Cost

| Input | Output | Sum | Zeros |
|---|---|---|---|
| **After the Burrows-Wheeler transform: runs become zeros** `cccc$aaaabbbb` | `3000120003000` | 9 | 9 of 13 |
| **The same text before the transform: no zeros** `abcabcabcabc$` | `1232222222223` | 27 | 0 of 13 |
| **Two letters taking turns: every number is 1** `abababab` | `01111111` | 7 | 1 of 8 |

The first two texts have exactly the same characters; the first is the transform of the
second. Before the transform, each character comes back three steps later, always at
position 2. After it, each run costs one number to reach the character and then zeros.

Each step walks at most the length of the list, so the cost is O(n · σ) for an alphabet of
σ symbols, and O(n) when most numbers are small, as they are after the transform. The list
takes O(σ) space. For bytes, σ = 256 and an array with shifting is as fast as a linked list.

## Pitfalls

- **Encoder and decoder must start from the same list.** Here it is the sorted characters
  of the input, which the decoder would have to be told; real formats use all 256 bytes,
  or send the set of bytes used, as bzip2 does.
- **Alternation is the bad case.** In **Two letters taking turns: every number is 1** each character has
  just been pushed back by the other, so every number is 1. Text with no locality, such
  as English before the transform, gives numbers spread over the whole range.
- **Applying it to the wrong data.** MTF helps after a transform that groups equal
  characters. On ordinary text it usually makes things worse for an entropy coder that
  already models frequencies.

## In practice

bzip2 compresses each block with the Burrows-Wheeler transform, then move-to-front, then a
run-length code for the zeros, then Huffman coding. Move-to-front is also a classic
**self-organising list**: moving each looked-up item to the front keeps the total search
cost within a factor of 2 of the best static order chosen in hindsight, a result of
Sleator and Tarjan that started the study of competitive analysis.
