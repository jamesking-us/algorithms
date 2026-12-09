## The idea

LZW replaces repeated stretches of text by numbers. Encoder and decoder keep the same
**dictionary** of phrases, each with a code. It starts with one phrase per character of
the alphabet, the codes 0, 1, 2, … in the tree on screen, and grows by one phrase for
every code sent.

The encoder reads the longest **phrase** that is in the dictionary: the pointer walks down
the tree one character at a time, and the range `phrase` grows over the input. When the
next character has no child to step to, it sends the phrase's code to `output`, adds the
phrase plus that character as a new child, and starts a new phrase at that character.
Each phrase that is sent is one character longer than something sent before, so the
phrases grow as the text repeats itself: in **TOBEORNOTTOBEORTOBEORNOT: phrases get longer as they repeat** the encoder
sends `T`, `O`, `B`, … one at a time at first, then `TO`, `BE`, `OR`, and later `TOB`,
`EO`, `RNO`. Its 24 characters become 16 codes.

The decoder gets only the codes, yet learns the same dictionary. After each code it knows
the phrase it just wrote and the one before it; the phrase the encoder added at that point
was the previous phrase plus the first character of the current one. Nodes turn
*Learned* as the decoder adds them.

## Why it works

The encoder adds the phrase `previous + c` at the moment it sends `previous`, and `c` is
the first character of what it sends next. So the decoder is always exactly one phrase
behind the encoder: when it reads a code, it has learned every phrase except the one the
encoder added last.

Usually the code is one it knows. The exception is when the encoder sends the phrase it
has just added, which happens when the text has the shape `c S c S c` with `c S` the
previous phrase. The decoder cannot look that code up, but it knows that the phrase is
`previous + c` and that it starts with `previous`, so `c` is the first character of
`previous`. **ABABABA: a code arrives before the decoder knows it** shows this once: code 4 arrives while the decoder knows only
`A`, `B`, `AB` and `BA`, and the note says it can only be `AB` plus `A`. In **A run of
As** it happens for every code after the first: the encoder sends `A`, `AA`, `AAA` and
`AAAA`, each the phrase it has just made.

## Cost

| Input | Characters | Codes | Phrases at the end |
|---|---|---|---|
| **TOBEORNOTTOBEORTOBEORNOT: phrases get longer as they repeat** | 24 | 16 | 21 |
| **ABABABA: a code arrives before the decoder knows it** | 7 | 4 | 5 |
| **A run of As: every code after the first is new to the decoder** | 10 | 4 | 4 |
| **No repeats: one code per character** | 6 | 6 | 11 |

With a trie, as here, each character of the input moves the pointer one step down, and
each code adds one node: O(n) time for encoding and decoding, and O(n) space for the
dictionary in the worst case. A hash map from (code, character) to code does the same with
less memory per phrase, and is what most implementations use.

Fewer codes than characters is not yet compression: a code needs more bits than a
character once the dictionary grows. A run of `k` equal characters takes about `√(2k)`
codes, and in general LZW reaches the entropy of a stationary source only as the input
grows long. On **No repeats: one code per character** nothing repeats, and each character costs a full code.

## Pitfalls

- **Forgetting the cScSc case** in the decoder. It looks like a corrupt input, and is
  missed by tests that use only natural text, where it is rare.
- **Unbounded dictionaries.** Real formats cap the code width (12 bits in GIF and Unix
  `compress`), and then either freeze the dictionary or reset it with a clear code. Both
  sides must make the same choice at the same code.
- **Code widths that change.** The encoder widens codes when the dictionary passes a power
  of two; the decoder, one phrase behind, has to widen one code earlier or later
  depending on the format (TIFF's "early change"). Off-by-one errors here are common.
- **Different starting dictionaries.** Encoder and decoder must agree on the alphabet and
  its order. Here it is the sorted characters of the input; real formats use all 256 bytes.

## In practice

LZW, published by Welch in 1984 from Lempel and Ziv's LZ78, was fast and simple enough
for the hardware of its day, and went into Unix `compress`, GIF, TIFF and early PDF.
Patents on it led to PNG, which uses DEFLATE instead: **LZ77** with a sliding window plus
Huffman coding, which compresses better and has replaced LZW nearly everywhere. LZW is
still the clearest example of a dictionary that both sides build without ever sending it.
