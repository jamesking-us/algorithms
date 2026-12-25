## The idea

Quicksort is the fastest comparison sort on most inputs and quadratic on a few.
[Heapsort](../heapsort/) is slower on most inputs and never worse than `O(n log n)`.
Introsort ("introspective sort") runs quicksort and watches how it is doing. If the
recursion goes deeper than it would on any reasonable input, the range that got that deep is
handed to heapsort.

Three algorithms take turns here, chosen by the size of the range and by the depth, which
is the third number in each frame of the call stack:

- **Fewer than 5 values:** insertion sort. Nothing beats it on a handful of values.
- **Depth at the limit:** heapsort, for that range only. The caption announces the switch
  and a bracket labelled `heap` appears under the range.
- **Otherwise:** one quicksort partition, then the two sides at depth + 1.

The limit is `2 · floor(log₂ n)`, shown as `depth limit`. A perfectly balanced quicksort
needs `log₂ n` levels; twice that is generous on ordinary input and a clear sign of trouble
when it is reached.

The pivot is the **median of three**: the first, middle and last values of the range are put
in order with three comparisons, and the middle one becomes the pivot (pink). That alone
defuses the classic bad cases. Choose **Already sorted**: every pivot is the true median,
the two sides are equal, and the depth never passes 2.

## Why it works

Each of the three parts sorts its range, so the result is sorted. The interesting claim is
the bound.

- Quicksort runs only at depths below the limit. The ranges at one depth do not overlap, so
  one level costs at most `n` comparisons, and there are at most `2 log₂ n` levels:
  `O(n log n)` in total, however bad the pivots are.
- Heapsort runs on ranges that do not overlap, at `O(m log m)` for a range of `m` values.
  Together that is at most `O(n log n)`.
- Insertion sort only ever sees fewer than 5 values at a time.

So the worst case is `O(n log n)`, and on inputs where quicksort behaves, heapsort never
runs and nothing is lost.

**Built to defeat median of three** shows the net catching a fall. The first, middle and
last values are 3, 15 and 7. Their median, 7, is the second smallest of all 24 values, so
the partition splits off a single value. The input is arranged so that this happens again
on what remains, every time: the ranges are 24, 22, 20… values long and the call stack grows
one frame per partition. Eight partitions, 136 comparisons, have placed only 16 values
when the depth reaches 8 and heapsort takes positions 16 to 23. Without the limit the
pattern would go on to the end, at about `n² / 4` comparisons.

## Cost

| Input | Comparisons | Deepest partition | Heapsort |
|---|---|---|---|
| **Random, 16 values** | 45 | depth 1 | never |
| **Already sorted** | 40 | depth 1 | never |
| **Built to defeat median of three** | 161 | depth 7 | 8 values |
| **Many equal values** | 137 | depth 7 | 6 values |

On random input introsort *is* quicksort: about `1.2 n log₂ n` comparisons with this pivot
rule. The worst case is a small multiple of that, because a range pays for quicksort's
wasted levels and then for heapsort.

Extra memory is the call stack, which the limit holds to `O(log n)`.

The thresholds here are small so that all three parts appear on 24 values. Libraries switch
to insertion sort below 16 to 32 values. The depth limit is the real one: `2 · floor(log₂ n)`
in GNU C++, two more in .NET.

## Pitfalls

- **Many equal values.** This partition sends everything equal to the pivot to the right.
  When most values are equal, as in the last input, each partition removes two values and
  the depth limit is reached without any adversary. Heapsort bounds the damage but does not
  undo it: [three-way quicksort](../three-way-quicksort/) sorts the same input with 48
  comparisons. Production versions partition so that equal values split evenly, or group
  them.
- **Heapsorting everything.** Only the range that went too deep is in trouble. The rest of
  the array is still being sorted well.
- **Losing count of the depth.** Real versions loop on one side instead of recursing. The
  depth must still go up on every partition, not on every call.
- **A limit that is too tight.** Heapsort is typically two to three times slower than
  quicksort on ordinary data, mostly because it jumps around the array. A limit near
  `log₂ n` would trigger it on harmless input.
- **It is not stable.** Partitioning and heapsort both carry values past equal values.

## In practice

David Musser described introsort in 1997, to give the C++ `std::sort` a guaranteed bound.
It is still what GNU's `std::sort` and .NET's `Array.Sort` do. The guarantee matters most
when the data comes from someone else: any quicksort with a fixed pivot rule has killer
inputs, and they can be generated mechanically by an adversary that answers the sort's
comparisons so as to make every pivot small. The input here was made that way.

Pattern-defeating quicksort, which Rust and Go adopted for their unstable sorts, is a
descendant. It keeps the heapsort fallback, triggers it by counting badly unbalanced
partitions instead of depth, shuffles a few values when it sees one, and handles equal values
and sorted input in linear time. LLVM's `std::sort` is still an introsort, with ideas borrowed
from it.