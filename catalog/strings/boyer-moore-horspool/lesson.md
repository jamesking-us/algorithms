## The idea

Put the pattern under the text and compare from the pattern's **right** end towards its
left. Then, whether or not it matched, look at one character: the character of the text
that sits under the pattern's last position.

- If that character does not occur in the pattern, no placement of the pattern that covers
  it can match. Slide the pattern past it: its whole length.
- If it does occur, slide the pattern just far enough to bring its rightmost occurrence
  under that character. The pattern's own last position does not count, because lining it
  up would mean not moving at all.

How far to slide for each character is worked out once, from the pattern alone. That is
the table `shift` on screen, with one column per distinct character of the pattern and a
column `other` for every character the pattern does not contain.

1. **Building the table.** Every column starts at m, the pattern's length. Then the
   pattern is read from left to right, leaving out its last character, and the entry for
   the character at position `k` becomes `m − 1 − k`, its distance from the end. A later
   occurrence overwrites an earlier one, so the rightmost wins.
2. **Searching.** At each stop the tiles are compared right to left, the text character
   under the pattern's last position is read, its column of the table is read, and the
   pattern slides that far.

In **NEEDLE in a haystack: most of the text is never read** the table is N 5, E 3, D 2,
L 1 and 6 for anything else. The second stop finds `S` under the last position, which is
not in the pattern, and the pattern jumps six places at once. The text has 24 characters;
only 9 of them are ever looked at.

## Why it works

Call the text character under the pattern's last position `c`. Slide the pattern right by
`s` places, with `s` less than m. Then `c` sits under position `m − 1 − s` of the pattern,
and a match needs that position to hold `c`.

The smallest `s` of at least 1 for which it does is given by the rightmost occurrence of
`c` among the pattern's first `m − 1` characters. Every smaller slide puts a different
character under `c` and cannot be a match. If `c` occurs nowhere among those characters,
every slide shorter than m fails for the same reason. So the table never skips a place
where the pattern occurs, and overlapping occurrences are found like any others.

The slide depends on `c` alone, not on where the comparison failed. That is Horspool's
simplification of the Boyer-Moore algorithm, which also uses the part of the pattern that
did match.

## Cost

| Case | Comparisons | When |
|---|---|---|
| Best | about n / m | The character under the last position is usually not in the pattern |
| Typical text | well under n | Large alphabet, pattern of several characters |
| Worst | (n − m + 1) · m | Every stop matches almost to the left end and then slides by one |

Building the table takes m steps plus one per column. A real implementation keeps a
column for every possible character, 256 for bytes.

| Input | Naive | Horspool |
|---|---|---|
| **NEEDLE in a haystack: most of the text is never read** | 26 | 12 |
| **EXAMPLE in an English sentence** | 27 | 15 |
| **ABRA in ABRACADABRA** | 16 | 9 |
| **Worst case: BAAA in a run of As** | 13 | 52 |

The last row is the bad case. `AAA` matches from the right at every stop, the `B` fails,
and the character under the last position is `A`, whose shift is 1. Naive matching, which
starts at the left, meets the `B` first and needs a single comparison per stop.

## Pitfalls

- **Including the pattern's last character when building the table.** Its entry would be
  0, and on meeting that character the search would stop moving.
- **Using the character where the mismatch happened.** That is the bad-character rule of
  the full Boyer-Moore algorithm. It can ask for a move to the left and needs a second
  rule to fall back on. Horspool always uses the character under the last position, and
  the shift is always at least 1.
- **Indexing the table with a signed character.** In C and C++ a `char` can be negative.
  Convert to `unsigned char` first.
- **Small alphabets.** With four letters, as in DNA, or with long runs of one character,
  most characters occur near the end of the pattern and the shifts are short.
- **Large alphabets.** A table with an entry for every Unicode character is wasteful. Use
  a map with a default, as the `other` column does here, or search the encoded bytes.

## In practice

The longer the pattern, the faster this runs, which is the opposite of naive matching.
That makes it a common choice for searching in text editors and in tools like `grep`, and
C++ offers it as `std::boyer_moore_horspool_searcher`. For very short patterns the table
is not worth building, and a loop that scans for the first character with vector
instructions is quicker.

It has no worst-case guarantee. Where one is needed, the full Boyer-Moore algorithm with
Galil's rule, the two-way algorithm and **Knuth-Morris-Pratt** are linear on every input.
