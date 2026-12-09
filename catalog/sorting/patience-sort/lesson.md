## The idea

Deal the values one at a time, like cards in the game of patience, onto a row of `piles`.
Each value goes on the **leftmost** pile whose top value is at least as large; if there is
none, it starts a new pile on the right. The top of a pile is its lowest entry on screen,
and the Variables panel counts the piles in use.

When every value has been dealt, each pile is in order, largest at the bottom, so its top
is its smallest value. The second phase is a merge of all the piles at once: the
smallest value left anywhere is on top of some pile. The `pile tops` queue holds one entry per
non-empty pile, a pile number ordered by the value on its top. Each step pops the smallest,
moves that value into the next slot of `a`, where it turns green, and puts the pile back in
the queue under its new top.

Between the two phases a few array slots turn the colour of a path. They are a longest
increasing subsequence of the input, explained below.

## Why it works

Two facts hold after every deal:

- **Each pile is in order, largest at the bottom.** A value only goes on a top at least as large.
- **The tops increase from left to right.** The new value went on the leftmost pile whose
  top was large enough, so the pile to its left has a smaller top. It is no larger than the
  top it covered, which was already smaller than the top of the pile to its right.

The second fact is what lets the deal find its pile by binary search, reading only a few
tops: the highlighted reads jump between piles rather than scanning them. The first
fact makes the merge correct, as in merge sort.

**Piles and increasing subsequences.** An increasing subsequence can use at most one value
from each pile, because the values on a pile never increase in the order they were dealt.
So no increasing subsequence is longer than the number of piles. Conversely, when a value is
dealt onto pile `p`, remember the top of pile `p - 1` at that moment: it is smaller and came
earlier. Following these links back from any value on the last pile gives an increasing
subsequence with one value per pile. That is the path marked in the array, and the note
gives its length. In **Random, 12 values** the four piles give `7, 15, 30, 59`.

## Cost

Dealing costs a binary search over the piles per value, `O(n log p)` for `p` piles. Merging
costs a priority-queue operation per value, also `O(n log p)`. With `p ≤ n` the whole sort is
`O(n log n)` comparisons, and it needs the piles as extra memory.

The number of piles decides the work:

- **Reversed** puts everything on one pile, which is already in order: the merge just takes
  the values off the top. This is the linear best case.
- **Already sorted** starts a new pile for every value: eight piles of one card each, and the
  merge does the most work.
- **Three distinct values** makes three piles, whatever the length: equal values stack on
  the same pile.

## Pitfalls

- **Leftmost, not any.** Placing a value on any suitable pile still sorts, but the tops no
  longer increase, binary search fails, and the pile count no longer equals the longest
  increasing subsequence.
- **"At least as large" versus "larger".** Allowing equal tops counts strictly increasing
  subsequences; requiring a strictly larger top counts non-decreasing ones.
- **Merging by scanning.** Looking at every top for each output value costs `O(n p)`; use a
  heap, as here, when there are many piles.

## In practice

Patience sort is rarely used to sort, though it suits data that arrives in long runs, and its
deal is the standard `O(n log n)` algorithm for the longest increasing subsequence, used
for instance by `diff` tools that align matching lines (patience diff in Git and Bazaar).
The card game analysis is due to Mallows in the 1960s; Aldous and Diaconis connected it to
the length of the longest increasing subsequence of a random permutation, about `2√n`.
