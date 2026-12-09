## The idea

Text repeats itself. LZ77, published by Lempel and Ziv in 1977, writes a repeated stretch
as a reference to the earlier copy: *go back this far, copy this many characters*. What is
written is a sequence of **tokens**, here of the form `(offset, length, next)`: copy
`length` characters starting `offset` characters back, then add the character `next`. A
token with length 0 is just one new character.

The encoder does not search the whole past, only a **window** of the most recent
characters, 8 in this lesson. That is the "sliding window" of the name: it follows the
position being encoded. The top row on screen is the input, and the part already encoded
is green.

For each token:

1. The bar `window` marks where a match may start.
2. Every start in the window is tried, nearest first. The characters from that start are
   compared with the characters from the current position, pair by pair, for as long as
   they agree. Both tiles of each pair are in the input row.
3. The longest stretch found gets the bar `match`, the character after the repeated part
   is read, and the token is added to `output`.

Then the tokens are decoded into a third row, `decoded`, to show that nothing was lost.
The bar `token` marks the token being read. Each copied character is read from `decoded`
itself, `offset` places back from its end, and added at the end.

**ABABCABABD: a short match, then a longer one** produces `(0,0,A)(0,0,B)(2,2,C)(5,4,D)`.
The third token says: go back 2, copy `AB`, add `C`. For the fourth, the nearest starts
give matches of length 0 or 2, and the start 5 back gives `ABAB`.

## Why it works

After the decoder has processed some tokens, `decoded` holds exactly the part of the input
that those tokens encode. A token only ever refers backwards, into text the encoder had
already encoded, so the decoder already has the characters it is asked to copy.

The copy is made one character at a time, and that makes a strange-looking case work: a
match longer than its offset. In **A run of As: the copy overlaps what it is copying** the
second token is `(1,6,A)`: go back 1 and copy 6 characters, when only one exists. The
first copy creates the character that the second copy reads, and so on. The encoder finds
such matches with no special handling, because its comparison simply runs on past the
current position into the text it is matching.

The window bounds every offset, so the decoder needs to keep only the last few characters
it produced, however long the text is. In **Sixteen characters: the window slides** the
last token is found in a window that starts at position 5; the first characters of the
input are no longer available to it.

## Cost

| | Time | Why |
|---|---|---|
| Encoding, as here | O(n · w · L) | For each token up to w starts, each compared for up to L characters |
| Encoding, with an index | about O(n) | A hash table from short strings to recent positions proposes the candidates |
| Decoding | O(n) | One read and one write per character |

Here w is the window size and L the longest match allowed. Decoding is much cheaper than
encoding, which suits data that is compressed once and read many times. Memory is O(w)
for both.

How much is saved depends on the text. The tokens on screen are written out as readable
characters, seven or eight tiles each; an encoder for real use would pack each one into
about two bytes. Even so, **No repeats: the output is longer than the input** shows the
cost of a text with nothing to refer to: four characters become four tokens, each larger
than the character it carries.

## Pitfalls

- **Decoding with a block copy.** Copying with a routine that assumes source and
  destination do not overlap breaks the overlapping case. Copy forward, one character at a
  time.
- **The last token.** This format ends every token with a character, so a match must stop
  one short of the end of the input. Without that limit the last token has nothing to
  carry.
- **Offsets are relative.** They count back from the current end of the output, not from
  the start of the text.
- **Greedy is not optimal.** Taking the longest match at each position can hide a much
  longer one that starts one character later. Good compressors look ahead before deciding.
- **Trusting the tokens.** A decoder that reads data from elsewhere must check that every
  offset points inside what it has produced and must limit how much a small input may
  expand to.

## In practice

Almost every general-purpose compressor in use is a descendant. DEFLATE, the format of
`zip`, `gzip` and PNG, is LZ77 with a 32 KB window whose tokens are then Huffman coded.
LZ4 and Snappy drop the entropy coding and tune everything for speed; Zstandard and Brotli
use much larger windows and stronger coding.

They share two changes to the scheme shown here. Tokens are either a literal character or
an (offset, length) pair, marked by a flag, so that a character with no match does not
drag two useless numbers along; this variant is called LZSS. And matches are found through
a hash table of three- or four-character strings, not by trying every start in the
window.

A different family, LZ78 and LZW, builds an explicit dictionary of phrases and refers to
them by number. GIF uses it.
