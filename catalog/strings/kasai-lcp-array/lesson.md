## The idea

The **LCP array** goes with a suffix array. Entry `k` says how many leading characters the
suffix in place `k` of the sorted order shares with the suffix in place `k − 1`, its
neighbour. For `banana` the sorted suffixes are `a`, `ana`, `anana`, `banana`, `na`, `nana`,
and the entries are 0, 1, 3, 0, 0, 2.

Comparing every pair of neighbours from scratch can cost O(n²) character comparisons: in a
run of one letter every pair shares almost everything. Kasai, Lee, Arimura, Arikawa and
Park (2001) found the order in which to do the comparisons so that the total is O(n).

On screen, row `sa` of the table `sorted` holds the suffix array, which the algorithm is
given; it is written in first. Then the table `rank` is filled with its inverse: under each
position of the text, the place its suffix has in the order. Kasai's loop then takes the
suffixes **in the order of the text**, not in sorted order. Pointer `i` on the text marks
the suffix being worked on and pointer `j` its neighbour, found as `sa[rank[i] − 1]`. Below,
the row `suffix` holds the suffix at `i` and the row `neighbour` holds the suffix at `j`,
character under character. Characters coloured *Shared* are known to agree; `h` counts them.
When a comparison fails or a suffix runs out, `h` is written into row `lcp`.

Then comes the step that makes the method fast. `i` moves on, and the first character of
`suffix` is cut off; that is exactly the next suffix of the text. Its first `h − 1`
characters stay coloured, and the next neighbour is drawn with the range `first h` over
its first `h − 1` characters. The comparison starts after them.

## Why it works

Say the suffix at `i` shares `h ≥ 1` characters with its neighbour, the suffix at `j`.
Drop the first character of both. The suffix at `i + 1` now shares `h − 1` characters with
the suffix at `j + 1`, and the suffix at `j + 1` still sorts before it, because they were in
that order and began with the same character. So at least one suffix that sorts before the
suffix at `i + 1` shares its first `h − 1` characters. Its own neighbour lies between the
two in sorted order, and everything between two suffixes that share a prefix shares that
prefix too. So the new neighbour also shares at least `h − 1` characters, and comparing them
again would only confirm it.

That is why `h` never has to start again from zero: it falls by at most one per step. In
**banana: h carried from one suffix to the next** the suffix `anana` shares 3 characters with
`ana`; one step later `nana` starts its comparison with `na` already 2 characters in, and
finds at once that `na` has run out.

The only place the loop sets `h` to 0 is the suffix that is first in sorted order, which has
no neighbour. By the same argument `h` is already 0 when the loop gets there: a larger `h`
would have put a suffix before it.

The final note uses the array. A text of n characters has n(n + 1)/2 substrings counted
at every place they start, one for each beginning of each suffix. The beginnings that a
suffix shares with its neighbour have been counted already, so the number of different
substrings is n(n + 1)/2 minus the sum of the entries: 15 for `banana`.

## Cost

Watch `i + h`, the position in the text just past the shared characters. When `i` moves on,
`h` falls by at most one, so `i + h` never goes down; each comparison that succeeds raises
it by one; and it never passes n. So at most n comparisons succeed, and each step has at
most one that fails: fewer than 2n comparisons in all. Kasai's algorithm takes O(n) time
and needs the rank array beside the suffix array: O(n) extra space.

| Input | n | Comparisons here | From scratch | Sum of `lcp` |
|---|---|---|---|---|
| **banana: h carried from one suffix to the next** | 6 | 5 | 8 | 6 |
| **aaaaaaaa: one long comparison, then h only falls** | 8 | 7 | 28 | 28 |
| **mississippi: h rises and falls, fewer than 2n comparisons** | 11 | 16 | 22 | 13 |

In **aaaaaaaa** the first suffix compares seven characters with its neighbour. Every later
suffix inherits `h − 1` and finds its neighbour exhausted at once: no comparisons at all,
while the entries still add up to 28. Comparing from scratch would have cost 28.

## Pitfalls

- **Walking in sorted order.** The saving comes only from taking suffixes in text order,
  where each is the one before minus a character. In sorted order neighbours have nothing to
  pass on.
- **Not decrementing `h`.** Keeping `h` as it is overcounts: the next suffix is one
  character shorter.
- **Resetting `h` to 0 every step.** The answer is still right, but the time is O(n²) again.
- **Running off the end.** Both `i + h` and `j + h` must be checked against n before a
  comparison. Texts without an end marker such as `$` meet this every time one suffix is a
  prefix of the other.
- **Which neighbour.** Here entry `k` compares places `k − 1` and `k`, and entry 0 is 0.
  Some texts store it the other way round, against the next suffix; the loop is the same
  with `rank[i] + 1`.

## In practice

The suffix array and the LCP array together do most of what a suffix tree does, in a
fraction of the memory: the longest repeated substring is the largest entry, the number of
distinct substrings is the formula above, and the longest common substring of two strings
comes from the array of their concatenation. Range-minimum queries over `lcp` give the
common prefix of any two suffixes, not only neighbours, in constant time.

The **Suffix array** topic builds the array by prefix doubling and then runs this same loop
as its last stage. Libraries such as `libdivsufsort` and `sdsl-lite` compute the LCP array
this way or with variants that save memory, such as Φ-arrays that avoid storing `rank`.
Genome tools use the result to find repeats, and compressed indexes such as the FM-index use
it to support searches the bare suffix array cannot answer.
