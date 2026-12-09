## The idea

Like **Boyer-Moore-Horspool**, Boyer-Moore puts the pattern under the text and compares
from the pattern's **right** end. When a comparison fails, two things are known, and
each gives a safe distance to slide:

- **Bad character.** The text character that failed, at pattern position `j`, has to be
  lined up with an occurrence of the same character in the pattern. Slide until the
  pattern's last occurrence of it is under it: `j − last[c]`. The table `last` holds that
  occurrence for each character of the pattern, and −1 in the column `other` for every
  character the pattern does not contain, which slides the pattern past it.
- **Good suffix.** The part of the pattern right of `j` matched. Slide until another copy
  of that suffix, with a different character before it, is under the text that matched.
  If there is none, slide until a prefix of the pattern lines up with the end of what
  matched, or past it altogether. Row `shift` of the table `good suffix` holds this
  distance for every `j`.

The pattern slides by the larger of the two, shown as `bad character` and `good suffix`
at each stop. After a full match it slides by `shift[0]`, the pattern's period.

The good-suffix table is built from row `suffix`: for each position `i`, the length of the
longest stretch ending at `i` that is also a suffix of the whole pattern. A stretch of
length `s` ending at `i` is a second copy of the suffix of length `s`, so a mismatch just
before that suffix, at `m − 1 − s`, can slide by `m − 1 − i`. Where `suffix[i]` reaches
all the way to the start, the pattern's prefix is also a suffix (a border), and that gives
the fallback shifts.

In **EXAMPLE in an English sentence: the good suffix MPLE jumps six** the third stop
matches `MPLE` and fails on `I` against `A`. The bad character `I` is not in the pattern,
which allows a shift of 3; but `MPLE` occurs nowhere else in `EXAMPLE`, and only the
prefix `E` can line up with its end, so the good suffix rule slides 6.

## Why it works

Both rules only rule out placements that cannot match.

A placement that matches must put a `c` under the failed text character `c`. Every
placement between the current one and the one that brings the last `c` of the pattern
there puts some other character there, so the bad character rule skips nothing. If that
`c` is right of `j`, the rule asks for a move left, which is never taken: the shift is at
least the good suffix shift, which is at least 1.

A placement that matches must also agree with the text that just matched, the suffix
right of `j`, wherever the two overlap. The good suffix shift is the smallest slide that
does, with a different character under position `j` (the text there is known not to be
`pattern[j]`). The test for this topic checks every entry against that definition.

## Cost

| Case | Comparisons | When |
|---|---|---|
| Best | about n / m | Most bad characters are not in the pattern |
| Typical text | well under n | Large alphabet, pattern of several characters |
| Worst, as here | O(n · m) | Many matches of a periodic pattern |
| Worst, with Galil's rule | O(n + m) | Remembers the part already matched after a full match |

Building the tables takes O(m + σ) with the linear-time method; the direct computation of
row `suffix` shown here is O(m²), which is nothing for a short pattern.

| Input | Naive | Horspool | Boyer-Moore |
|---|---|---|---|
| **EXAMPLE in an English sentence: the good suffix MPLE jumps six** | 27 | 15 | 15 |
| **GCAGAGAG in DNA: both tables at work** | 30 | | 17 |
| **BAAA in a run of As: Horspool's worst case is linear here** | 13 | 52 | 16 |
| **ABAB in ABABABABAB: after a match, slide by the period** | 19 | | 16 |

The third row is the point of the good suffix rule. Horspool's single table sees an `A`
under the last position each time and slides by 1, rereading `AAA` at every stop. Here
the matched suffix `AAA` occurs nowhere else in `BAAA` with something other than `B`
before it, so the pattern jumps 4: every text character is read once. Naive matching
still wins on this input because it starts at the `B` and fails at once.

## Pitfalls

- **Taking only the bad character rule.** It can ask for a negative shift, as it does at
  every stop of **BAAA in a run of As: Horspool's worst case is linear here** (`bad character` is −3). On its own it needs a
  fallback of 1, and then has Horspool's quadratic worst case.
- **The weak good suffix rule.** Lining up any other copy of the suffix, without checking
  that the character before it differs, is still correct but slides less often. The strong
  rule, used here, is what gives the linear bound with Galil's rule.
- **Off-by-one errors in the tables.** The two passes that fill row `shift` are short but
  easy to get wrong. Test against the definition, as this topic's tests do.
- **Indexing by a signed character.** In C and C++ convert to `unsigned char` before using
  a character as a table index.

## In practice

Boyer-Moore and its variants are the standard choice for searching a long text for one
pattern of moderate length. GNU `grep` uses Boyer-Moore with Horspool-style tables for
fixed strings, and C++ offers `std::boyer_moore_searcher` beside
`std::boyer_moore_horspool_searcher`. In practice the bad character rule does most of the
work on natural-language text, and many libraries drop the good suffix table. It earns
its keep on small alphabets and repetitive data, such as DNA in **GCAGAGAG in DNA: both tables at work**.

For many patterns at once, **Aho-Corasick** is the tool; for a guaranteed linear bound
with simpler code, **Knuth-Morris-Pratt** or the **Z algorithm**.
