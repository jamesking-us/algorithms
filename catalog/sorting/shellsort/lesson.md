## The idea

Insertion sort moves a value one position per swap, so a value that starts far from home
costs many swaps. Shellsort runs insertion sort over values that are `gap` positions apart,
first with a large gap, then with smaller ones, and finally with gap 1. A swap now moves a
value `gap` positions at once. By the time the gap is 1 the array is nearly sorted, and
plain insertion sort finishes quickly.

The Variables panel shows the current `gap`. Watch how far apart the two compared bars are,
and how far a swap carries them. The gaps used here come from the sequence 1, 4, 13, 40, ...,
each three times the last plus one. The first pass uses the first of them that reaches a
third of the length, and the later passes work back down to 1. For 16 values that is 13,
then 4, then 1.

Like the insertion sort topic, this version moves values by swaps so that you can follow the
bars. Shifting instead of swapping saves writes in the same way.

## Why it works

The last pass has gap 1. That is insertion sort, which sorts any input, so the result is
always correct. The earlier passes exist only to make the last one cheap.

A pass with gap `h` leaves the array **h-sorted**: every value is no larger than the one `h`
positions to its right. A later pass with a smaller gap does not undo that. So when the last
pass starts, the array is still sorted for every earlier gap, and no value has far to go.

## Cost

It depends on the gap sequence, and the best sequence is not known. For the gaps used here
the worst case is `O(n^1.5)`; the average case has not been worked out. Halving the gap each
time, as in Shell's original version, can be quadratic.

Choose **Reversed**: 22 swaps, where insertion sort needs 120 for the same 16 values. On
**Small values at the far end** it is 30 against 60. On **Already sorted** each pass makes
one comparison for every value it visits and no swap: 30 comparisons in three passes.

## Pitfalls

- **A sequence that does not end with 1.** Only the gap-1 pass guarantees a sorted result.
- **Gaps that share factors.** With gaps 8, 4, 2 the odd and even positions never meet until
  the last pass, which then has all the work to do.
- **The loop bound.** The inner loop needs `j >= gap`, not `j > 0`.
- **It is not stable.** A long swap can jump over an equal value.

## In practice

Shellsort is a dozen lines, uses no extra memory and no recursion, and is fast enough for
arrays of a few thousand values. That makes it a common choice in small embedded code. For
large arrays the `O(n log n)` sorts win.
