## The idea

To compare two DNA or protein sequences, write one above the other, inserting gaps (`-`) so that
alike characters line up. Every column then scores: `match` if its two characters are equal,
`mismatch` if they differ, and `gap` if one of them is a gap. The **Needleman-Wunsch** algorithm
finds an alignment of the whole of both strings with the highest total score.

It fills a table over prefixes, as edit distance does. The cell in row `i`, column `j` holds
the best score for aligning the first `i` characters of `a` with the first `j` of `b`. The top
row and left column are all gaps: `j × gap` and `i × gap`. Every other cell takes the best of
three ways to end the alignment:

- `a[i]` above `b[j]`: the cell diagonally up and left, plus `match` or `mismatch`;
- `a[i]` above a gap: the cell above, plus `gap`;
- a gap above `b[j]`: the cell to the left, plus `gap`.

The bottom-right cell is the best score. A walk back from it, each time to a neighbour the score
came from, marks the alignment in orange, and the two lines on the right spell it out: green
columns match, grey ones are mismatches, and `-` is a gap.

## Why it works

Look at the last column of a best alignment of the two prefixes. It holds `a[i]` and `b[j]`,
or `a[i]` and a gap, or a gap and `b[j]`; nothing else is possible. Whatever is left of the
alignment must be a best alignment of the shorter prefixes, or a better one could replace it.
So the best score is the best of the three cases, each built on a cell already filled in.

The scores decide what "best" means. In **GATTACA and GCATGCU** a match scores 1 and a mismatch
or a gap −1. The best score is 0, reached by `G-ATTACA` over `GCA-TGCU`: four matches, two
mismatches and two gaps. **The same strings with costly gaps** charges −3 for a gap, and the
best alignment changes to one with no gaps at all, `GATTACA` over `GCATGCU`, scoring −1.

**A short string against a long one** has to spend gaps on the extra length. With matches worth
2, `-AC-G-T` over `AACGGTT` keeps all four characters of `ACGT` on matches.

**Alike in the middle, not at the ends** shares `AGTG` in the middle. A global alignment must
still account for the unlike ends, and they pull the score down to 3. Smith-Waterman, the local
version, finds the shared part alone.

## Cost

There are `(n + 1)(m + 1)` cells, each taking constant work: **O(nm)** time and space. The
score alone needs only two rows. Hirschberg's algorithm recovers the alignment itself in linear
space, by finding where a best alignment crosses the middle row and recursing on both halves.

## Pitfalls

- **The first row and column are not zeros.** They count gaps. Zeros there let the alignment
  skip the start of either string for free, which is a different problem.
- **The walk back must use the same scores.** A step is valid only if the score really came
  from that neighbour; checking with the wrong `match`, `mismatch` or `gap` walks off the best
  path.
- **More than one best alignment.** Ties are common. This walk back prefers the diagonal, then
  a gap in `b`, then a gap in `a`; another order gives another, equally good alignment.
- **Linear gap costs.** Here every gap column costs the same, so one long gap costs as much
  as several short ones. Biology usually prefers one long gap; affine gap costs (a large cost to
  open a gap, a small one to extend it) need three tables instead of one (Gotoh's algorithm).

## In practice

Needleman and Wunsch published the method in 1970 to compare protein sequences, and it is still
how two sequences of similar length are compared end to end. Real scoring uses substitution
matrices such as BLOSUM62 for proteins, which score every pair of amino acids by how often one
replaces the other in related proteins, together with affine gap costs. The same table, with
different scores, gives edit distance and the longest common subsequence.
