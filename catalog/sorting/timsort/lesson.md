## The idea

Real data is rarely in random order. It comes with stretches that are already sorted: a log
with a few late entries, a table sorted by one column and now wanted by another. Timsort is
a merge sort that looks for those stretches, called **runs**, and merges them instead of
starting from single values.

It reads the array once from left to right. The range labelled `rest` is what it has not
reached yet. At each step it:

1. **Finds a run.** It compares neighbours until the order breaks. A run that rises is taken
   as it is. A run that falls strictly is reversed in place, which costs half as many swaps
   as it has values.
2. **Extends a short run.** A run shorter than `min_run` is padded with the values that
   follow it, and insertion sort puts them in order. Here `min_run` is 4 so that it shows on
   twenty values; real implementations compute it from `n` and it comes out between 32 and 64
   (an array shorter than 64 is simply insertion-sorted).
3. **Pushes the run on a stack** and merges runs near the top until the stack is in shape
   again (the rule is below).

The stack is drawn on the array itself: `1st run` is the bottom of the stack and always
starts at position 0, and each run above it starts where the one below ends. The variable
`run lengths` lists the lengths from the bottom up. A merge copies its two runs into
`buffer` and writes them back in order.

In **Three runs already in order** the scan finds runs of 9, 6 and 5 with 19 comparisons and
no writes at all. Two merges finish the job. **Random: every run is extended** is the other
extreme: the natural runs are two or three values long, each becomes a run of four by
insertion sort, and from there on it is an ordinary merge sort.

## Why it works

Every run on the stack is sorted, the runs sit side by side in the array, and a merge joins
two neighbours into one sorted run. When the input is used up, the remaining runs are merged
from the top down until one is left, and that one is the whole array.

The stack rule decides **when** to merge. Reading down from the top, call the top three
lengths `Z`, `Y` and `X`. Timsort wants

- `Y > Z`: each run is longer than the one above it, and
- `X > Y + Z`: each run is longer than the two above it together.

When a push breaks the rule, `Y` is merged with the shorter of its two neighbours, and the
check repeats. The caption says which inequality failed. In **A merge below the top of the
stack** the lengths become 5, 4, 6: 5 is not more than 4 + 6, and the 5 is shorter than the
6, so the 1st and 2nd runs are merged and the newest run stays on top untouched.

The rule buys two things. Lengths grow at least as fast as the Fibonacci numbers going down
the stack, so the stack holds only about `log n` runs. And the runs that get merged are of
similar length, which keeps all the merging together within `O(n log n)`.

Only neighbours are ever merged. That is what keeps the sort **stable**, together with two
details you can watch. In a merge, when the two front values are equal the left one is
written first. And a falling run must fall *strictly*: in **Falling runs are reversed** the
first run stops at position 8, because the 14 at position 9 is not smaller than the 14
before it. Had it been taken into the run, the reversal would have put the second 14 ahead
of the first. The values on screen are plain numbers, so you cannot see two 14s change
places; with records sorted by one field you could.

## Cost

| Input | Comparisons | Writes |
|---|---|---|
| Already sorted, or strictly falling | `n - 1` | none (`n / 2` swaps if falling) |
| A few long runs | `n` to find them, plus the merges | only the merges |
| Random | about `n log₂ n` | about `n log₂ n` |

On the four inputs here Timsort makes 48, 47, 51 and 52 comparisons. Plain merge sort makes
63, 54, 49 and 60 on the same values: on random data the two are level, and the more order
there is, the further ahead Timsort gets. The writes show it more clearly: 60 for the three
runs against 176 for merge sort.

The worst case is `O(n log n)`, and the extra memory is `O(n)`.

This version leaves out three refinements of the real thing:

- **Galloping.** When one run wins seven times in a row, real Timsort stops comparing one
  value at a time and searches ahead (1, 3, 7, 15… positions) for how many values it can
  copy as a block.
- **Copying only the shorter run.** The real merge moves just the shorter run to the buffer
  and merges from that end, so the buffer never holds more than `n / 2` values. It first
  skips the part of each run that is already in place. Here both runs are copied, and the
  merge stops as soon as the left run is used up.
- **Binary insertion.** Short runs are extended by an insertion sort that finds each
  position by binary search.

## Pitfalls

- **Reversing a run that is merely non-increasing.** Equal values would swap. Rising runs
  may contain equal neighbours; falling runs may not.
- **Checking the rule only for the top three runs.** After a merge lower down, the three
  runs *below* the top can break the rule too. This went unnoticed in CPython and Java for
  over a decade, until an attempt to verify the Java version formally found it in 2015: the
  stack could outgrow the space set aside for it. The second test in `merge_collapse`, which
  looks one run deeper, is the fix.
- **Merging runs that are not neighbours.** It would be simpler to merge the two shortest
  runs wherever they are, but that carries values past equal values in the run between.
- **Choosing `min_run` carelessly.** If `n / min_run` is just over a power of two, the last
  merge joins a huge run with a tiny one. The real rule picks `min_run` so that the count of
  runs is a power of two or just under.

## In practice

Tim Peters wrote it for Python's `list.sort` in 2002. Java uses it for `Arrays.sort` on
objects and for `Collections.sort`, and JavaScript's V8 and Swift adopted it later. All of
them need a stable sort for objects, and comparing objects is expensive, which is exactly
what Timsort economizes. Since version 3.11 CPython decides which runs to merge by a newer
rule (powersort) that is provably close to the best possible; everything else is as here. For arrays of numbers, where stability means nothing and a
comparison costs a nanosecond, the same libraries use a quicksort variant instead: see
[introsort](../introsort/).
