## The idea

Naive matching throws knowledge away. When it has matched five characters of the pattern
and the sixth differs, it slides the pattern one place and compares those same characters
of the text again. But it knows what they are: they are the first five characters of the
pattern. Where the pattern could fit next can therefore be worked out from the pattern
alone, before the text is ever seen.

A **border** of a string is a proper prefix of it that is also a suffix of it. `ABAB` has
the border `AB`; `ABABA` has the borders `ABA` and `A`. If `j` characters of the pattern
have matched and the longest border of those `j` characters has length `b`, the nearest
place the pattern can fit is the one where that border, which has just been seen as a
suffix, becomes the prefix: the pattern jumps `j − b` places, and its first `b` characters
are already known to match.

Two phases are on screen.

1. **The failure function.** The table below the pattern has one column per character of
   the pattern. Entry `k` is the length of the longest border of the pattern's first `k + 1`
   characters. It is built by comparing the pattern with itself, and the bars `prefix` and
   `suffix` show the border that is being extended.
2. **The search.** Pointer `i` is the place in the text and pointer `j` the place in the
   pattern. While the characters agree, both move right. On a mismatch after `j` matches
   the algorithm reads entry `j − 1` of the table, moves `j` back to that value, and the
   pattern slides so that `j` is under `i` again. Pointer `i` never moves left.

In **ABCDABD: the classic example** the pattern first fails after `ABC`, which has no
border, so it jumps clear of everything it matched. Later it fails after `ABCDAB`, whose
border is `AB`: the pattern slides four places, and the comparison carries on at the third
character of the pattern without looking at `AB` again.

## Why it works

Before every comparison, the `j` characters of the text just before `i` equal the first
`j` characters of the pattern, and every occurrence that starts further left has already
been reported.

Suppose the comparison fails, and suppose the pattern did occur at some start between the
current one and `i`. The text from that start up to `i` is then a prefix of the pattern,
because the pattern occurs there, and also a suffix of the `j` matched characters, because
that is what the text holds. So it is a border of the matched part. The longest border
gives the leftmost such start, and nothing before it can be an occurrence: the jump skips
only places that cannot match.

The table is built by the same argument applied to the pattern itself. A border of the
first `k + 1` characters is a border of the first `k`, extended by one character. So the
candidates are the longest border, then the longest border of that border, and so on, and
the table built so far lists them. **ABABAC: borders inside borders** shows the chain at
the final `C`: the border `ABA` cannot be extended, nor can its own border `A`, nor can
the empty border, and the entry is 0.

## Cost

| Phase | Comparisons at most | Why |
|---|---|---|
| Failure function | 2m | Each one either extends the border or shortens it, and it cannot be shortened more often than it was extended |
| Search | 2n | Each one either moves `i` right or slides the pattern right |

Time is O(n + m) in every case, and the table takes O(m) memory.

| Input | Naive | Knuth-Morris-Pratt (table + search) |
|---|---|---|
| **ABCDABD: the classic example** | 40 | 7 + 26 |
| **The naive worst case: AAAB in a run of As** | 52 | 5 + 28 |
| **ABABAC: borders inside borders** | 42 | 7 + 21 |
| **No match, only near misses** | 33 | 7 + 18 |

The second row is the input on which naive matching does worst. Here every mismatch on the
`B` keeps the border `AA`: the pattern slides one place, and the two `A`s it kept are not
compared again.

## Pitfalls

- **Reading the wrong entry.** After `j` matched characters the entry to read is `j − 1`:
  the border of what matched, without the character that failed.
- **Counting the whole string as its own border.** A border must be a proper prefix.
  Otherwise the pattern would "jump" by nothing, forever.
- **Starting again from nothing after a match.** After a full match, continue from the
  border of the whole pattern, as the code does. Resetting `j` to 0 misses occurrences that
  overlap, such as `ABA` twice in `ABABA`.
- **Moving `i` after a mismatch when `j > 0`.** The character at `i` has not been matched
  yet. It is compared again, against a different character of the pattern.
- **Patterns longer than the text, and the empty pattern.** The loop here stops as soon as
  the rest of the text is shorter than the rest of the pattern. Decide separately what an
  empty pattern means.

## In practice

Knuth-Morris-Pratt gives a guarantee: linear time whatever the input, and no backing up in
the text. The second matters when the text cannot be re-read, as with a stream from a
network or a pipe; the algorithm needs one character at a time and remembers only `j`.

On ordinary text it is seldom the fastest. Mismatches there mostly happen on the first
character, where the table gives nothing that naive matching does not have, and methods
that skip characters, such as **Boyer-Moore-Horspool**, read less of the text. Library
searches tend to use those, or the two-way algorithm, which keeps the linear guarantee
with constant extra memory.

The lasting part is the failure function. Extended from one pattern to a set of patterns
stored in a trie it becomes the failure links of **Aho-Corasick**, and the table itself
answers questions about a string's structure, such as its shortest period: m minus the
last entry. The same information in another form is the Z array of the **Z algorithm**.
