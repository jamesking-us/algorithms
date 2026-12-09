## The idea

For a string `s`, the **Z array** says, for every position `i`, how many characters
starting at `i` agree with the start of the string. In `AABCAABXAAAZ` the entry at
position 4 is 3: the text from there reads `AAB`, the same as the first three characters,
and then `X` differs from `C`. Entry 0 is left empty; the whole string agrees with itself,
which says nothing. The array is the row of numbers on screen, one under each character.

Working out every entry by comparing from scratch can cost n² comparisons. The Z algorithm
remembers one thing: of all the stretches found so far that are copies of a prefix, the
one that reaches furthest right. This is the **Z-box**, from `l` to `r`. On screen it is
the bar `box`, and the bar `prefix` marks the start of the string that it is a copy of.
The two bars always have the same length and cover the same letters.

For a position `i` there are three cases.

- **Outside the box.** Nothing is known. Compare with the start of the string, one
  character at a time.
- **Inside, and the copy says the match ends before the box does.** Position `i` in the
  box corresponds to position `i − l` in the prefix, whose entry is already in the table.
  That entry is the answer. The table cell is read and written; no characters are compared.
- **Inside, and the copy says the match reaches the end of the box.** Everything up to `r`
  is known to match. What lies beyond `r` has never been looked at, so comparing carries on
  from `r + 1`, and the box moves to start at `i`.

To **search** with it, compute the Z array of pattern + `$` + text. Wherever an entry
equals m, the pattern's length, the pattern occurs there. Position `i` of the joined string
is position `i − m − 1` of the text. The separator, which occurs in neither string, stops
any match from running on past the pattern. In **Searching for ABA in ABABACABA** the
entries at 4, 6 and 10 are 3, so the pattern occurs at 0, 2 and 6 of the text.

## Why it works

The box is a copy of the prefix: `s[l..r]` equals `s[0..r−l]`. So for `i` inside it, the
text from `i` to `r` equals the text from `i − l` to `r − l`. Let `k` be the entry at
`i − l`.

If `k` is less than the `r − i + 1` characters that remain in the box, then `k` characters
at `i` match the prefix, and the next one does not, because its copy at `i − l + k` did
not. The entry at `i` is exactly `k`. If `k` is at least `r − i + 1`, the copy only proves
that the match reaches `r`, and comparing must continue from there. In **AABCAABXAAAZ:
values copied inside the box**, the box `AAB` at positions 4 to 6 gives the entries at 5
and 6 without a comparison.

The time is linear because `r` never moves left. Every comparison that succeeds moves `r`
one place to the right, which can happen at most n times, and every position has at most
one comparison that fails.

## Cost

Fewer than 2n comparisons, O(n) time, and O(n) memory for the array. Searching is
O(n + m) time and, as written here, O(n + m) memory, because the joined string and its
whole array are kept.

**A run of As: one box does all the work** needs 7 comparisons for 8 characters, all of
them at position 1. After that the box covers the rest of the string and every entry
comes from it. **ABABABAB: the box is extended, never re-read** is the same in two steps:
one failed comparison at position 1, six successful ones at position 2, and nothing after.
Comparing from scratch would take 28 and 16 comparisons.

## Pitfalls

- **Copying without the limit.** The entry at `i − l` may claim more than the box holds.
  Beyond `r` the copy proves nothing; taking the value unchanged reports matches in text
  that was never examined.
- **Inclusive or exclusive `r`.** Both conventions are common, and the comparisons with
  `r` differ by one between them. Here `r` is the last position inside the box.
- **Moving the box backwards.** Replace the box only when the new stretch ends further to
  the right.
- **A separator that occurs in the data.** Then an entry can exceed m and matches are
  missed or misplaced. For arbitrary bytes there is no spare character; compute the Z
  array of the pattern alone and run the same three cases over the text, without joining
  them.
- **Entry 0.** Some texts define it as n, some as 0, some leave it undefined. Check before
  combining code from two sources.

## In practice

The Z array and the failure function of **Knuth-Morris-Pratt** hold the same information,
and each can be computed from the other in linear time. Many people find the Z array the
easier of the two to reason about, and Gusfield's textbook on string algorithms derives
the preprocessing for Knuth-Morris-Pratt and Boyer-Moore from it.

Besides searching, it answers questions about the structure of a string. The shortest
period of `s` is the smallest `p` with `p` plus the entry at `p` equal to n: 2 for
`ABABABAB`. The same test finds every border, and so tells whether a string is a repeated
block. For searching, **Knuth-Morris-Pratt** is usually preferred when memory matters,
since it keeps a table for the pattern only and reads the text as a stream.

The idea of keeping the furthest-reaching known region and answering from its mirror
image comes back in **Manacher**, where the region is a palindrome.
