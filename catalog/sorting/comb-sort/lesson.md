## The idea

Bubble sort compares neighbours, so a small value near the end (a *turtle*) moves left only
one step per pass. Comb sort compares values a `gap` apart instead, the way Shellsort does for
insertion sort. A pass with a large gap moves a turtle a long way in one swap. After each pass
the gap shrinks by a factor of 1.3, and once it reaches 1 the passes are ordinary bubble
sort passes, which continue until one makes no swap.

Watch the variable `gap` and the pairs being compared: for 16 values the gaps are 12, 9, 6,
4, 3, 2 and then 1. Each gap is the one before times 10, divided by 13 and rounded down. Using
integers here, rather than dividing by 1.3, means every language computes the same gaps.

## Why it works

Comb sort ends only after a pass with gap 1 that makes no swap. Such a pass has compared
every pair of neighbours and found them in order, so the array is sorted. The passes with
larger gaps do not affect correctness at all; they only make the final bubble sort passes
cheap. Each swap with gap `g` puts two values that were out of order into order, removing
at least one inversion and often many.

## Cost

| Input | Comparisons | Swaps | Gap-1 passes | Bubble sort |
|---|---|---|---|---|
| **Already sorted** | 75 | 0 | 1 | 15 comparisons |
| **Random, 16 values** | 90 | 17 | 2 | 110 comparisons, 55 swaps |
| **Reversed** | 90 | 14 | 2 | 120 comparisons, 120 swaps |
| **Small values at the far end** | 90 | 26 | 2 | 110 comparisons, 60 swaps |

Choose **Small values at the far end**. Six values from 3 to 30 sit at the end, where bubble
sort would move each of them one step per pass. The first pass, with gap 12, swaps four of
them to the front in four swaps; the pass with gap 9 carries 3 and 7 from positions 10 and 11
to positions 1 and 2. By the time the gap is 1 every value is at most a step or two from
home: one gap-1 pass makes the last three swaps and a second one finds nothing to do.

**Reversed** is easy for comb sort: each swap carries a value a whole gap towards home, so
14 swaps do what costs bubble sort 120, and the passes with gaps 9, 4 and 2 find nothing to
swap at all. **Already sorted** is where comb sort loses: it has no
early exit until the gap reaches 1, so it pays for all the gap passes, about `n log n`
comparisons, where bubble sort stops after `n-1`.

The number of gap passes is about `log₁.₃ n`, and on random input comb sort usually needs
only a few passes with gap 1, so it behaves much like an `n log n` sort in practice. No
tight bound on its average cost is known, and the worst case is still `O(n²)`.

## Pitfalls

- **Shrinking too fast or too slowly.** With a factor of 2 the gaps miss too many turtles;
  with 1.1 there are too many passes. Measurements by Lacey and Box put the sweet spot near
  1.3.
- **Ending when the gap reaches 1.** The first pass with gap 1 may still swap. Keep
  making gap-1 passes until one makes no swap.
- **Floating-point gaps.** Dividing by 1.3 in floating point can round differently in
  different languages and change the gap sequence; integer arithmetic avoids that.

## In practice

Comb sort is short, in place and much faster than bubble sort, but it is not stable (a long
swap can jump a value over an equal one), and library sorts such as introsort and Timsort
beat it. A common refinement, *Combsort11*, replaces a gap of 9 or 10 with 11, which avoids
a slow gap sequence. Comb sort to bubble sort is what Shellsort is to insertion sort.
