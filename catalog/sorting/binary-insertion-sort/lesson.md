## The idea

Insertion sort keeps the left part of the array sorted and adds one value at a time. Plain
insertion sort finds the new value's place by walking left, comparing with each neighbour in
turn. But the part it walks through is sorted, so the place can be found by **binary search**
instead: compare with the middle of the sorted part, keep the half that must contain the place,
and repeat.

Each round therefore has two separate phases, and the picture shows them one after the other:

- **Probes.** The bracket `search` narrows over the sorted `prefix`, and the pointer `mid`
  marks each comparison with the new value, which waits at the pointer `key`. The counter
  `probes` adds them up.
- **Shifts.** Once the place is known, every larger value moves one slot right, and the held
  value drops into the gap. The counter `shifts` adds up the moves.

Beside them, `comparisons by scanning` shows how many comparisons plain insertion sort would
have made for the same rounds, so the saving (or the loss) is visible as the sort runs.

## Why it works

Before round `i`, `a[0..i-1]` is sorted. The search looks for the first value in it that is
**strictly larger** than `a[i]`: while `lo < hi`, everything left of `lo` is at most `a[i]` and
everything from `hi` on is larger. Each probe moves one of the two bounds past `mid`, so the
range shrinks and the search stops with `lo == hi`, the boundary. Shifting `a[lo..i-1]` right
by one and writing the held value at `lo` gives a sorted `a[0..i]`.

Searching for the first *larger* value, not the first equal one, puts the new value after
any equal ones. Choose **Repeated values: equal ones keep their order**: the sort is stable,
like plain insertion sort.

## Cost

Round `i` makes at most `⌈log₂(i + 1)⌉` comparisons, so the whole sort makes at most about
`n log₂ n` of them: 33 for 12 values, and **Reversed: the most shifts** uses all 33. Plain
insertion sort would have needed 66 there.

The moves do not improve at all. A value still has to travel past every larger value before
it, one slot at a time, so the number of shifts equals the number of inversions, up to
`n(n-1)/2`. **Reversed** shifts 66 times, exactly as many as plain insertion sort swaps.
**Random, 12 values** makes 28 probes instead of 41 comparisons, and still 32 shifts.

| Input | Probes | Comparisons by scanning | Shifts |
|---|---|---|---|
| Random, 12 values | 28 | 41 | 32 |
| Already sorted | 25 | 11 | 0 |
| Reversed | 33 | 66 | 66 |

So binary insertion sort is still `O(n²)` in time. It wins only where a comparison costs
much more than a move: comparing long strings, or records through a slow user-supplied
function.

## Pitfalls

- **Already sorted input gets slower.** Choose **Already sorted: searches, but no shifts**.
  Plain insertion sort checks one neighbour per round, 11 comparisons in all; binary search
  makes 25, because it never looks at the neighbour first. Checking `a[i-1] <= a[i]` before
  searching restores the best case.
- **Searching for the first equal value.** It inserts the new value before its equals and
  breaks stability.
- **Off-by-one bounds.** The search range is `0..i`, with `hi` exclusive: the new value may
  belong at the very end, where it already is.
- **Expecting `O(n log n)`.** Only the comparisons are logarithmic per round; the shifting is
  still linear.

## In practice

Binary insertion sort is the small-run sort inside **Timsort**, the standard sort of Python
and of Java for objects: short runs are extended to a minimum length with binary insertion,
because comparing objects through a comparator is slow and moving references with a block
copy (`memmove`, `System.arraycopy`) is fast. A block copy also moves the whole tail in one
operation, which hides much of the shifting cost on real machines. For large arrays, the idea
of leaving room so that shifts stay short leads to **library sort**.
