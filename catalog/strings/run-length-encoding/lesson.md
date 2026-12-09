## The idea

Many kinds of data repeat the same symbol many times in a row: a line of a scanned page
is mostly white pixels, a simple drawing has large areas of one colour. Run-length
encoding writes each such **run** as two things: how long it is, and what it repeats.
`WWWWWWWWWWWW` becomes `12W`.

On screen the top row is the input. The encoder works through it run by run:

1. It reads the first character of a run.
2. It compares each following character with that first one, as long as they are equal.
   The bar `run` then covers the whole run.
3. It adds the length, in decimal, and the character to `encoded`, and marks the run as
   encoded.

The decoder reads `encoded` one character at a time. Digits build up `count`
(`count = count × 10 + digit`, so `12` is read as 1 and then 12); a character that is not
a digit ends the token, marked by the bar `token`, and is written out `count` times into
`decoded`.

In **AAAABBBCCDAA: runs of different lengths** the encoder writes `4A3B2C1D2A`: twelve
characters become ten. The two runs of `A` are coded separately: run-length encoding only
sees neighbours.

## Why it works

Every character of the input belongs to exactly one run, and the runs follow each other
in order. The encoder writes the runs in that order, each as a count and a character, so
the encoded text lists the input's runs exactly.

The decoder must be able to find where each token ends. Here a token is digits followed
by one character that is not a digit, so the first non-digit ends it. That is why the
input may not contain digits: `377777` would be encoded as `13` and `57`, and the decoder
would read `1357` as a single count with no character after it.

## Cost

| | Time | Space |
|---|---|---|
| Encoding | O(n) | O(1) beyond the output |
| Decoding | O(n + output) | O(1) beyond the output |

Each input character is compared once, so both directions are linear and need no memory
of what came before. That makes the method easy to build into hardware and to run on a
stream.

How much it saves depends entirely on the runs. A run of length L costs the digits of L
plus one character.

| Input | Input length | Encoded length |
|---|---|---|
| **AAAABBBCCDAA: runs of different lengths** | 12 | 10 |
| **A line of pixels: long runs compress well** | 25 | 8 |
| **Runs of two: no saving at all** | 12 | 12 |
| **No runs: the output is twice as long** | 8 | 16 |

A run of two costs two characters either way, so **Runs of two: no saving at all** breaks
even. A run of one costs two characters for one, so **No runs: the output is twice as
long** doubles in size: the worst case.

## Pitfalls

- **Expansion.** Text without runs grows. Formats that use run-length encoding
  usually mark which parts are runs and copy the rest literally: PackBits, used in TIFF,
  writes a header byte that says either "repeat the next byte k times" or "copy the next
  k bytes as they are".
- **Counts that look like data.** Writing counts as decimal digits only works if the data
  has no digits. Binary formats store the count in a byte of its own, which also caps a
  run at 255 or so; a longer run is split into several.
- **Off by one.** Forgetting to emit the last run when the input ends, or reading one past
  the end while looking for the end of a run.
- **Long counts.** A count is not always a single digit, so the decoder must accumulate
  digits, as `count` does here, not read one digit and move on.

## In practice

Run-length encoding is rarely used alone on text, but it is everywhere as a stage.
Fax machines code each scan line as alternating runs of white and black pixels, then
give common run lengths short codes. BMP and TGA images, the PCX format, and early game
graphics use it for areas of flat colour. JPEG run-length codes the zeros among its
quantised coefficients before Huffman coding them.

In general-purpose compressors it appears after a transform that creates runs. The
**Burrows-Wheeler transform** gathers equal characters together, **move-to-front coding**
turns repeats into runs of zeros, and bzip2 run-length codes those zeros before its final
Huffman stage.
