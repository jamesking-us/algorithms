## The idea

LZ78 (Lempel and Ziv, 1978) replaces repeated stretches of text by references to a
**dictionary** of phrases that encoder and decoder build in step. Phrase 0 is the empty
phrase, at the root of the tree on screen. Every pair the encoder sends adds exactly one
phrase, numbered 1, 2, 3, … in the order they are made.

The encoder starts each phrase at the root. It reads characters and walks down the tree, one
link per character, as long as a link for the next character exists: the pointer `phrase`
moves down and the range `phrase` grows over the input. When the next character has no
link, the phrase read so far is the longest one the dictionary knows. The encoder sends a
**pair**: the number of that phrase and the character that leaves it. The pair goes into
the next column of the table `output`, and the phrase plus the character becomes a new child
in the tree, with the next number. The pointer goes back to the root.

In **ABBCBCABABCAABCAAB: each phrase is an old one plus a character** the pairs are
(0, A), (0, B), (2, C), (3, A), (2, A), (4, A), (6, B): the phrases `A`, `B`, `BC`, `BCA`,
`BA`, `BCAA`, `BCAAB`. Each new phrase extends one made before, so the phrases lengthen where
the text repeats itself.

The decoder never sees the tree. It reads the pairs from the table, writes phrase `index`
followed by the character, and learns that string as its next phrase. The nodes turn
*Learned* as the decoder makes them: one per pair, in the same order as the encoder.

## Why it works

Two facts keep encoder and decoder in step.

1. **Every phrase is an older phrase plus one character.** So the dictionary is closed under
   taking prefixes, which is why a trie stores it: the path to a phrase passes through the
   nodes of all its prefixes.
2. **A pair carries everything needed to make the new phrase.** The decoder already knows
   phrase `index`, because numbers are only ever sent for phrases made earlier, and the pair
   names the extra character outright.

Unlike LZW, LZ78 never sends a number the decoder does not know yet: the character travels
with the number, at the price of a bigger pair.

The input may end in the middle of a walk, on a phrase that is already known. Then there is
no next character, and the last pair is sent without one. **ABABABAB: the input ends inside a
known phrase** shows this: after `A`, `B`, `AB` and `ABA`, only `B` is left, phrase 2, so the
last pair is (2, −) and teaches the decoder nothing new.

## Cost

| Input | Characters | Pairs | Phrases made |
|---|---|---|---|
| **ABBCBCABABCAABCAAB: each phrase is an old one plus a character** | 18 | 7 | 7 |
| **A run of 15 As: phrases of 1, 2, 3, 4 and 5 characters** | 15 | 5 | 5 |
| **ABABABAB: the input ends inside a known phrase** | 8 | 5 | 4 |
| **ABCDEF: no repeats, so every pair carries one character** | 6 | 6 | 6 |

With a trie each character of the input moves the pointer one link down, and each pair adds
one node: O(n) time to encode and to decode, and O(n) space for the dictionary. The table
has one column per input character because that is the most pairs there can be, as in
**ABCDEF**, where every pair is (0, c) and the output is larger than the input.

How well it compresses depends on how fast phrases grow. In the best case, a run of one
letter, the phrases have lengths 1, 2, 3, …, so n characters need about √(2n) pairs. In
general, for a long text from a stationary source, the number of bits per character tends to
the entropy of the source: LZ78 is *universal*, which is the result that made it famous.
Short texts compress poorly, because the dictionary starts empty and every pair costs a
number and a character.

## Pitfalls

- **The last phrase.** If the input ends during a walk, that phrase must still be sent, and
  without a character. Forgetting it loses the end of the text; inventing a character adds
  one.
- **Numbering.** The empty phrase is 0, and phrase k is made by pair k. Off by one here and
  the decoder extends the wrong phrase.
- **Unbounded growth.** The dictionary grows by one phrase per pair for ever. Real
  implementations cap it and then stop adding, start over, or prune.
- **Bit widths.** The number in pair k is below k, so it needs only ⌈log₂ k⌉ bits. Sending
  every number at full width wastes much of the gain on short inputs.

## In practice

LZ78 itself is rarely used today; its importance is as the root of a family. **LZW**
(Welch, 1984) drops the character from the pair by starting the dictionary with every single
character; it was used in Unix `compress`, GIF and early PDF and TIFF files, and its patents
shaped the history of those formats. Its sibling **LZ77** keeps a sliding window of recent
text instead of a dictionary and is the basis of `gzip`, `zip`, PNG, `zstd` and `brotli`.

The trie walk on screen is also how the LZ78 idea is used outside compression: the number of
phrases LZ78 makes, the *Lempel-Ziv complexity*, is a measure of how repetitive a sequence
is, used in genomics and in the analysis of signals.
