## The idea

A language model does not read letters or words. It reads **tokens**: pieces of text taken
from a fixed list, each known to the model only by its number. The **tokenizer** is the
component that cuts text into those pieces and gives back their ids. **Byte-pair encoding**
(BPE) is the most common way to build one.

Training starts with every word of a corpus split into single characters. Then one step is
repeated: count every pair of neighbouring symbols, take the most frequent pair, and merge
it into one new symbol everywhere it occurs. Each merge adds one token to the vocabulary.
After m merges the vocabulary holds the single characters plus m longer pieces, and the
list of merges, in order, is the tokenizer.

Encoding new text replays that list: split each word into characters, then apply merge 1
wherever it fits, then merge 2, and so on. What is left are the tokens.

Nothing on screen is a stand-in. No model is involved: a tokenizer is a table built from
text before any model is trained, and this is the real algorithm on a corpus of a few
words. The *words* table shows each distinct word with its count and its current split,
*pair counts* shows this round's pairs with the winner marked, and *vocabulary* has one
column per token id: the token and the two symbols it was merged from. After training, the
*encoding* table splits the text to encode and the *token ids* sequence collects the result.

## Why it works

A pair that occurs often is worth one symbol: merging it shortens the corpus by as many
symbols as the pair has occurrences, which is the most any single merge can save. Frequent
words therefore collapse into one token after a few merges, while rare words stay as a
handful of pieces that are themselves common: stems, endings, single letters.

In **low, lower, newest, widest: six merges, then two words never seen** the ending
"est" is learned first (e+s, then es+t: both occur 9 times, in newest and widest), then
"low" and "new". Neither "lowest" nor "newer" is in the corpus, yet both encode:
lowest = low + est, newer = new + e + r. That is the point of subword tokens: a small
vocabulary that still covers words it never saw.

Replaying the merges in order reproduces, for every training word, exactly the split it
ended training with: encoding applies to the word the same merges, in the same order, that
training applied to it.

**aaabdaaabac: a pair that overlaps itself** shows the two rules that make the result
well defined. In "aaa" the pair a+a occurs at two overlapping places, so its count is 4,
but a merge scans from the left and uses each symbol once: "aaa" becomes aa + a and only
two merges happen. And when two pairs are equally frequent, the one met first wins. Any
fixed rule would do, but the encoder and the trainer must use the same one.

## Cost

| Measure | Cost |
|---|---|
| Training as shown | O(m · n): each of m merges recounts all n symbols of the corpus |
| Training with pair counts updated in place and a priority queue | about O(n log n) |
| Encoding a word of length L as shown | O(m · L): every merge is tried |
| Encoding by repeatedly merging the pair of lowest rank | O(L²), or O(L log L) with a heap |
| Memory | O(n) for the corpus, O(m) for the merges |

The corpus is stored as distinct words with counts, so n is the number of characters in the
distinct words, not in the whole text.

## Pitfalls

- **Tokens are not words or characters.** "newer" is three tokens here and "low" is one.
  Limits and prices that are stated in tokens cannot be converted from a word count without
  running the tokenizer.
- **A vocabulary belongs to its corpus.** **Too many merges: every training word becomes
  one token** asks for 20 merges and stops at 12, when no pair is left. The vocabulary has
  then memorised the corpus: "lower" is one token, but the unseen "lowest" is still
  low + est. More merges make frequent text shorter and add rarely used tokens.
- **Unknown characters.** In **hug, pug, pun, bun: then a letter the vocabulary lacks** the
  letter m never occurred in training, so "mug" gets the id −1 for its first symbol.
  Production tokenizers avoid this by starting from the 256 byte values instead of letters,
  so that every text has an encoding.
- **Greedy, not optimal.** "aaaab" encodes as aa + aa + b, three tokens, although the
  vocabulary holds aaab and a + aaab would be two. The merge order decides the split;
  nothing searches for the fewest tokens.
- **No spaces here.** This version splits on spaces and forgets them. Real tokenizers keep
  the space as part of a token (usually at its start), so that text can be decoded exactly.
- **A model is tied to its tokenizer.** The model learned what id 13 means. Changing the
  merge list afterwards changes every id.

## In practice

Language models are trained and served with a byte-level BPE tokenizer or a close relative
(WordPiece, unigram tokenizers), with vocabularies of tens of thousands of tokens learned
from very large corpora. Everything downstream is counted in tokens: the size of the
context, the output limit, the price of a request. Different model families have different
vocabularies, so the same text has different token counts in each. Implementations keep
the pair counts up to date as they merge instead of recounting, and cache the encoding of
common words.
