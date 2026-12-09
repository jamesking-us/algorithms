## The idea

A **palindrome** reads the same in both directions: `ANANA`, `ABBA`. The task is to find
the longest one inside a text. The direct way tries every centre and grows outwards while
the two ends agree. On a text such as a run of one letter that costs n² comparisons.

Two things are awkward. A palindrome of odd length has its centre on a letter, one of even
length has it between two letters, and code that treats both is repetitive. So the
algorithm works on a padded copy of the text, with a separator before, between and after
its characters: `CABBAGE` becomes `#C#A#B#B#A#G#E#`. **That padded string is what is on
screen.** In it every palindrome has odd length and one centre tile, a letter or a `#`.
The **radius** of a centre is how many tiles its palindrome extends to each side, and it
equals the length of the palindrome in the original text. The radii are the row of numbers
under the tiles.

The second awkward thing is the repeated work, and removing it is Manacher's algorithm.
Keep the palindrome found so far that reaches furthest right: the bar `palindrome`, with
the pointer `centre` under its middle. Take a position `i` inside it. Its mirror image on
the other side of `centre` has been dealt with already, and a palindrome is the same on
both sides, so whatever surrounds the mirror image surrounds `i` too, as far as the bar
reaches.

- If the mirror image's palindrome ends strictly inside the bar, the radius at `i` is the
  same number. It is copied: the table is read and written, and no tiles are compared.
- If it reaches the edge of the bar or beyond, the radius at `i` is at least the distance
  from `i` to the edge. Comparing carries on outwards from there. The two tiles that light
  up are always mirror images of each other around `i`.
- If `i` is not inside the bar, start from radius 0.

At the end the centre with the largest radius gives the answer. Its letters are marked as
the answer, and the variable `longest palindrome` shows them without the separators. In **CABBAGE: an
even palindrome, centred between two letters** the winning centre is the `#` between the
two `B`s, with radius 4.

## Why it works

Let the bar be centred at `c` and end at `r`, and let `j = 2c − i` be the mirror image of
`i`. Reflection around `c` maps the bar onto itself and swaps `i` with `j`, so the tiles
around `i` are the tiles around `j` in reverse order, for as long as both stay inside the
bar.

If the palindrome at `j` ends strictly inside the bar, the two tiles just beyond its ends
are inside the bar too, and they differ. Their reflections, just beyond the same radius
around `i`, differ as well. So the radius at `i` is exactly that at `j`. Otherwise the
reflection only shows that the palindrome at `i` reaches `r`; tiles beyond `r` have never
been looked at and must be compared.

The time is linear for the same reason as in the **Z algorithm**. Every comparison that
succeeds pushes `r` one tile to the right, and `r` never moves back; every centre has at
most one comparison that fails.

## Cost

O(n) time and O(n) memory: 2n + 1 tiles, one radius each, and fewer than two comparisons
per tile.

**A run of As: every centre starts at the edge** is the input on which growing from
scratch is slowest: 49 comparisons for 15 tiles. Here it takes 13. In the left half each
centre starts from what its mirror image gives and adds two comparisons that succeed; in
the right half every radius is read off its mirror image and no tiles are compared.
**ALGORITHM: nothing longer than one letter** is the opposite case. No palindrome reaches
beyond the next centre, nothing can be reused, and every centre spends its own one or two
comparisons: 24 for 19 tiles.

## Pitfalls

- **Copying past the edge.** The mirror image may have a larger radius than the bar has
  room for. Beyond the edge nothing is known, so the value must be cut down to the distance
  to the edge before comparing continues.
- **Converting back.** A centre at padded position `p` with radius `R` is the stretch of
  the text that starts at `(p − R) / 2` and has length `R`. Getting this wrong by one is
  the usual bug.
- **Worrying about the separator.** It may even occur in the text. Tiles at even positions
  are separators and tiles at odd positions are letters, and two tiles compared are always
  an even distance apart, so separators are only ever compared with separators.
- **Running off the ends.** Growing must stop at the first and last tile. Some versions add
  two different sentinel characters at the ends to avoid the test.
- **Ties.** Several palindromes can share the greatest length. This implementation returns
  the first.

## In practice

For short strings, growing around every centre is simpler and fast enough; it is quadratic
only when the text is full of long palindromes. Manacher's algorithm matters when the text
is long or the bound has to hold for any input, and as a building block: the radius array
describes every palindrome in the text at once. The number of palindromic substrings is
the sum of ⌈R / 2⌉ over all centres, the longest palindromic prefix or suffix can be read
off, and so can the fewest characters to add to make the whole text a palindrome.

Other ways to the same answers are hashing with a binary search on the radius, in
O(n log n), and the palindromic tree, which stores each distinct palindrome once.
