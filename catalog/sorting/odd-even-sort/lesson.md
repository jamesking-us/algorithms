## The idea

Split bubble sort's pass into two halves that do not overlap. In one phase compare the pairs
(0,1), (2,3), (4,5), … and swap any pair that is out of order; in the next phase compare
(1,2), (3,4), (5,6), …; and so on, alternating. The variables `phase` and `pairs` on screen
say which phase is running and which pairs it compares.

No position belongs to two pairs of the same phase, so all comparisons of a phase are
independent of each other. With one processor per pair, a whole phase takes one step. The
player shows the comparisons one after another, but they could all happen at once: think of
each phase as a single tick of a clock.

## Why it works

**`n` phases always suffice** for `n` values, whatever their order (Habermann, 1972). The
easiest proof uses the *0-1 principle*: a fixed sequence of compare-and-swap steps sorts
every input if it sorts every input of zeros and ones. With only zeros and ones, each 1
moves right by one position per phase once nothing blocks it, and a short argument shows the
last 1 to arrive is home within `n` phases.

The code also stops early, after two phases in a row without a swap. Between them those two
phases have compared every neighbouring pair, so the array is sorted.

## Cost

| Input | Phases | Comparisons | Swaps |
|---|---|---|---|
| **Already sorted** | 2 | 11 | 0 |
| **Neighbours swapped** | 3 | 17 | 3 |
| **Random, 12 values** | 12 | 66 | 32 |
| **Reversed** | 12 | 66 | 66 |

On one processor the work is that of bubble sort, `O(n²)` comparisons, and the number of
swaps is the number of inversions. On `n/2` processors the time is the number of phases:
`O(n)`.

Choose **Random, 12 values**. It has only 32 inversions, half as many as **Reversed**, yet it
is not sorted until the end of phase 11, and the loop runs to its limit of twelve. The
reason is the 3 at position 10: a value moves at most one position per phase, and the 3 has
ten positions to go. The number of phases depends on how far values must travel, not on how
many pairs are out of order. **Reversed** needs every one of its twelve phases: the bound is
tight. **Neighbours swapped** has three pairs out of order, all fixed in the first phase, and
two quiet phases confirm it.

## Pitfalls

- **Stopping after one quiet phase.** A phase compares only every other pair. One phase with
  no swap says nothing about the pairs it skipped; it takes two in a row.
- **Running both kinds of pair in one loop.** Then a value can move several places in one
  phase, which is bubble sort again, and the pairs are no longer independent.
- **Fewer than `n` phases without a check.** As a fixed network (no early stop) it needs all
  `n` phases; `n-1` is not enough for every input.

## In practice

Odd-even transposition sort is the classic sorting algorithm for a linear array of
processors that can only talk to their neighbours, and it appears in parallel computing
courses and on GPUs for small arrays. As a sorting network it uses `n(n-1)/2` comparators in
`n` layers; bitonic sort and Batcher's odd-even merge sort use far fewer layers,
`O(log² n)`, which is why they are preferred for large networks.
