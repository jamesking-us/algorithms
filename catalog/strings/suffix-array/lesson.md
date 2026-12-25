## The idea

Sort all the suffixes of a text, and write down where each one starts. That list of
numbers is the **suffix array**. For `banana` the suffixes in order are `a`, `ana`,
`anana`, `banana`, `na`, `nana`, and the array is 5, 3, 1, 0, 4, 2. Every substring of the
text is the beginning of some suffix, so in the sorted list all the places where a
substring occurs stand next to one another, and binary search finds them.

Sorting the suffixes as ordinary strings is slow, because comparing two of them can take
n steps. Three things are on screen.

1. **Prefix doubling.** The table `keys` has a column under every position of the text.
   Row `rank` first ranks each suffix by its first character alone. Each round then pairs
   a suffix's rank with the rank of the suffix `k` places to its right, in row `next`.
   The first rank stands for the first `k` characters and the second for the `k` after
   them, so sorting the pairs sorts the suffixes by their first `2k` characters. Row `sa`
   of the table `sorted` receives the order, the pairs are numbered to give the new ranks,
   and `k` doubles. A column of `sa` is coloured once no other suffix shares its rank: it
   will not move again. When every rank is different, the order is final.
2. **The LCP array.** Row `lcp` says how many leading characters each suffix shares with
   the one before it in sorted order. The bars `suffix` and `neighbour` under the text
   show the two being compared.
3. **Search.** With a pattern, the pattern slides under the suffix it is being compared
   with, and `lo` and `hi` close in on the first suffix that does not sort before it.

A suffix that ends before position `i + k` has nothing to pair with. It gets −1, which
sorts before every rank: a string sorts before any longer string that begins with it. This
does the work of the end marker `$` that many descriptions append to the text, without
changing the text.

In **banana: the suffix array, the LCP array, the longest repeat** two rounds are enough.
After the first, the suffixes starting `an` share a rank and so do those starting `na`;
the second tells `ana` from `anan` and `na` from `nana`.

## Why it works

After a round with a given `k`, two suffixes have the same rank exactly when their first
`2k` characters are the same, and a smaller rank exactly when those characters sort
first.

Assume this holds for `k` characters. The first `2k` characters of the suffix at `i` are
its first `k` followed by the first `k` of the suffix at `i + k`. Comparing two such
strings means comparing the first halves and, if they are equal, the second halves, and by
the assumption that is comparing the pair `(rank[i], rank[i + k])`. So one sort of
number pairs does the work of comparing strings of length `2k`, and numbering the sorted
pairs restores the claim for `2k`. Once `2k` reaches n nothing more can be equal, since no
two suffixes have the same length.

Kasai's algorithm rests on one observation. If the suffix at `i` shares `h` characters
with its neighbour in sorted order, drop the first character of both: the suffix at
`i + 1` shares at least `h − 1` characters with some suffix that sorts before it, and so
at least that many with its own neighbour, which lies between the two. Taking the suffixes
in text order, each comparison can therefore start `h − 1` characters in. In
**abababab: long repeats need every round** the entries are as large as 6, and most are
filled in after one comparison or none.

The largest entry of `lcp` is the longest substring that occurs twice: two occurrences of
a substring are the beginnings of two suffixes, and the suffixes between them in sorted
order begin with it too.

## Cost

| Step | Time | Why |
|---|---|---|
| Prefix doubling | O(n log² n) | At most ⌈log₂ n⌉ rounds, each one sort of n pairs |
| The same with a radix sort | O(n log n) | The pairs are numbers below n, so each round can be sorted in O(n) |
| LCP array (Kasai) | O(n) | The shared length rises by one per successful comparison and falls by at most one per suffix |
| Search for a pattern of length m | O(m log n + occurrences) | Each step of the binary search compares at most m characters |

The code here sorts with the language's own sort, which gives the first line. The rounds
stop as soon as the ranks are all different: text without long repeats needs few.

| Input | Rounds | Character comparisons for `lcp` | Sum of the entries of `lcp` |
|---|---|---|---|
| **banana: the suffix array, the LCP array, the longest repeat** | 2 | 5 | 6 |
| **abababab: long repeats need every round** | 3 | 7 | 21 |

Comparing each pair of neighbours from scratch costs at least the sum in the last column.
Memory is two or three arrays of n numbers.

## Pitfalls

- **Pairing with a rank past the end.** The suffix at `i + k` may not exist. Its place
  must be taken by something smaller than every real rank, not by 0, which is a real rank.
- **Stopping after a fixed number of rounds.** Stop when the ranks are all different, or
  when `k` has reached n. Stopping early leaves ties in whatever order the sort left them.
- **Numbering the pairs by position in the sorted list.** Equal pairs must get equal
  ranks, or the next round compares numbers that mean nothing.
- **An unstable order between languages.** Equal pairs can be sorted either way. Here ties
  are broken by position, so every implementation produces the same intermediate arrays.
- **Off by one in `lcp`.** Here entry `j` compares the suffixes in places `j − 1` and
  `j`, and entry 0 is 0. Other texts attach the number to the earlier of the two.
- **Forgetting to reset the shared length.** When a suffix is first in sorted order it has
  no neighbour, and the count for the next suffix starts again from 0.

## In practice

A suffix array answers "where does this pattern occur?" for any pattern, after one
preparation of the text. That is the opposite trade from **Knuth-Morris-Pratt** and
**Aho-Corasick**, which prepare the patterns and read the text each time. It is the choice
when the text is fixed and the questions keep coming: a genome, a corpus, a source tree.

It holds the same information as a suffix tree in a fraction of the memory, a few bytes
per character against twenty or more, and together with the LCP array it can do nearly
everything a suffix tree can. **Search mississippi for ssi: two hits** uses the pair as
intended: binary search finds the first suffix that begins with the pattern, and `lcp`
says how many of the following suffixes begin with it as well.

Real libraries do not use prefix doubling. SA-IS builds the array in linear time. The
algorithm in `libdivsufsort` takes O(n log n) in the worst case but is very fast in practice.
The array is also the route to the Burrows-Wheeler transform, on which `bzip2` and the
FM-index of read aligners such as BWA and Bowtie are built: those search a compressed text
without ever expanding it.