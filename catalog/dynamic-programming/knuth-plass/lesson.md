## The idea

A paragraph must be broken into lines no wider than the column. The space left at the end of a
line shows as a ragged edge, or, in justified text, as stretched gaps between words. One very
loose line looks worse than several slightly loose ones. So each line gets a **badness**: the
square of the room left over. The last line is free, since it is allowed to end short. The
best layout has the least total badness.

**First fit** is the obvious method. Put each word on the current line if it fits, and start a
new line if it does not. It never looks ahead. Filling one line to the brim can leave the next
line nearly empty.

**Least badness** is the dynamic program behind the Knuth-Plass algorithm. Let best[j] be the
least total badness of the first j words, with a line ending after word j. The last of those
lines holds words i+1 to j for some i, so

best[j] = min over i of best[i] + badness(words i+1 to j),

taken over every i whose line still fits. best[0] = 0, and best[n] is the answer.

The array **words** holds the word lengths. The range **line** marks the line being tried,
and the pointer **line ends** marks the word that ends it. The table **best** fills from left
to right, one column per word. Its second row, line starts, records the word that begins the
last line of the best layout so far. The two planes, **first fit** and **least badness**, set
the paragraph in a column of the given width. Each word is a box, alternate lines are in two
colours, the shaded strip is the room left over, and the vertical line is the right margin.

## Why it works

Any layout of the first j words ends with some last line, starting at some word i+1. The
lines before it are a layout of the first i words. For the total to be least, that earlier
layout must itself be the best one for i words. If it were not, swapping in the better one
would improve the total. So trying every possible last line, each added to the best layout
before it, is enough. This is the same argument as in **word break** and **edit distance**: the
best answer for a prefix is built from best answers for shorter prefixes.

Squaring the room left is what makes the method spread space out. Two lines with 5 spaces
each cost 25 + 25 = 50. One full line and one with 10 spaces cost 0 + 100 = 100.

## Cost

For each j, the inner loop tries last lines of growing length until one no longer fits. With
lines of at most w words, that is O(n·w) work in all, and O(n²) if lines can hold every word.
Computing each line's width from scratch, as this page does for clarity, adds another factor
of w. A running sum, or prefix sums of the lengths, removes it. Memory is O(n) for best and the
line starts.

**Width 16: first fit leaves one very loose line.** First fit puts "the sky was blue" on line 1,
exactly 16 wide. "and so" is left with 10 spaces, badness 100, and the total is 105. Least
badness moves "blue" down. Lines 1 and 2 then have 5 spaces each, and the total drops to 55.

**Width 17: first fit is already the best.** One more column changes everything. "and so
everything" now fits exactly, first fit has total badness 17, and the table finds nothing
better.

**A word as long as the line forces a loose line either way.** "incomprehensible" is 16
letters and fills a line alone, so the line before it is short. First fit leaves "was" alone
there, with 13 spaces, for a total of 169. Least badness spreads the shortfall over two lines,
"my uncle" and "said it was", for 64 + 25 = 89.

## Pitfalls

- **Greedy is not wrong, only short-sighted.** For many widths first fit is optimal, as with
  width 17. Testing one width proves little.
- **The last line.** Counting it like the others pulls words down to fill it, which looks odd.
  Here it is free.
- **Words longer than the line.** No layout fits them. Real systems hyphenate or let the
  line overflow, and the program must allow for that case, or it finds no layout at all.
- **Ties.** Several layouts can have the same least badness. This page keeps the first last
  line it tries with that badness, which is the shortest.

## In practice

Professional typesetting systems break paragraphs this way, with a richer model, as Knuth and
Plass first described it. Lines are made of boxes, stretchable glue and penalties. Badness
depends on how far the glue must stretch or shrink. Hyphens, consecutive hyphenated lines and
very loose lines next to very tight ones all cost extra penalties. Only the "active"
breakpoints, from which a line could still reach the current word, are kept, so the cost stays
close to linear. Many text editors and web browsers still use first fit, because it is fast
and works line by line as text arrives. Web style sheets now have a setting that asks for a
balanced layout instead.

Stand-ins: the widths are counted in characters of a fixed-width font, every space is one
character wide, and nothing is hyphenated.
