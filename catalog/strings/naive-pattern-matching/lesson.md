## The idea

To find a short string, the **pattern**, inside a long one, the **text**, try every place
it could start. Put the pattern under position 0 of the text and compare the two character
by character from the left. At the first difference, or after the whole pattern has
matched, slide the pattern one position to the right and start comparing again from its
first character.

On screen the pattern sits under the stretch of text it is being compared with. A pair of
tiles lights up green when the characters are equal and orange when they differ. Text that
has matched the whole pattern stays green.

In **ABRA in ABRACADABRA** the pattern matches at once at position 0, then fails on the
first or second character at each of the next six positions, and matches again at
position 7.

## Why it works

An occurrence of the pattern has to start somewhere, and there are only n − m + 1 places
where a pattern of length m fits in a text of length n. The algorithm tries all of them
and, at each, checks all m characters unless one of them rules the place out. Nothing is
skipped, so nothing can be missed, including occurrences that overlap one another
(**Matches that overlap**).

## Cost

| Case | Comparisons | When |
|---|---|---|
| Best | about n | The first character of the pattern is rare in the text |
| Typical text | about n + m | Most tries fail within a character or two |
| Worst | (n − m + 1) · m | Nearly every try matches almost to the end |

The algorithm keeps no tables, so it needs no extra memory and no preparation.

**No match, and every try fails at once** is the good case: D, the first letter of the
pattern, is nowhere in the text, so each position costs one comparison. **Worst case: AAAB
in a run of As** is the bad one. At every position the pattern matches three As before it
fails on the B, and after each failure the algorithm goes back and compares the same As of
the text again. Watch the comparisons counter: 52 comparisons for a text of 16 characters.

## Pitfalls

- **Stopping too early or too late.** The last place the pattern fits is n − m. Going
  further reads past the end of the text; stopping sooner misses a match at the very end.
- **A pattern longer than the text.** n − m + 1 is then zero or negative, and the loop must
  not run at all.
- **The empty pattern.** By the usual convention it occurs at every position, 0 to n. Decide
  what your function returns for it rather than leaving it to chance.
- **Characters are not always bytes.** Comparing strings in an encoding such as UTF-8 byte
  by byte finds matches, but positions are then byte offsets, not character counts.

## In practice

For short patterns and ordinary text this simple loop is hard to beat, and library
functions such as C's `strstr` and Python's `in` started out as little more than this,
tuned to scan quickly for the first character. What it wastes is everything it learned
from a partial match: after matching AAA and failing, it knows the next three characters
of the text and compares them again anyway. **Knuth-Morris-Pratt** uses that knowledge so
that it never moves backwards in the text, **Boyer-Moore-Horspool** uses it to skip ahead
by more than one position, and **Rabin-Karp** replaces most character comparisons with a
single number per position.
