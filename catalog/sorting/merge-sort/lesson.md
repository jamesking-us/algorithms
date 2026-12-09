## The idea

Split the array in half, sort each half the same way, then **merge** the two sorted halves.
Merging is easy: look at the front value of each half, take the smaller, repeat.

The call stack shows the splitting. The work happens on the way back up. Each merge copies
its part of the array down into the second row, `aux`, where the two halves are labelled
`left run` and `right run`, then writes the values back up in sorted order. During the last
merge every value written is final and turns green.

`aux` is scratch space. It starts as a copy of the array, but only the part a merge has just
copied down is ever read.

## Why it works

A range of one value is sorted. If both halves of a range are sorted, the merge makes the
whole range sorted, so by induction every call leaves its range sorted.

During a merge, `i` and `j` are the fronts of the two runs. Everything already written back,
`a[lo..k-1]`, is in order and no larger than anything still waiting in either run. The
smaller of the two front values is the smallest value left, so it goes next.

When the two fronts are equal the left one is taken. Equal values keep their order: merge
sort is **stable**.

## Cost

| Case | Comparisons | When |
|---|---|---|
| Best | about `½ n log₂ n` | One run empties first in every merge, as on sorted or reversed input |
| Worst | `n log₂ n - n + 1` | The runs interleave to the last value |

(Exact for `n` a power of two.) The order of the input changes only the number of
comparisons. The copying is the same every time: each of the four inputs here ends with 88
writes, 44 values copied down into `aux` and 44 written back. The recursion is only about
`log₂ n` deep, as the call stack shows.

The price is memory: a second array of `n` values.

## Pitfalls

- **Taking the right value on a tie.** That breaks stability.
- **Allocating a new buffer in every merge.** Allocate one and pass it down.
- **Forgetting the leftovers.** When one run is used up, the rest of the other must still be
  copied. Here the tests `i > mid` and `j <= hi` take care of it.
- **Overflow in the midpoint.** With fixed-width integers `(lo + hi) / 2` can overflow on
  huge arrays; `lo + (hi - lo) / 2` cannot.

## In practice

Merge sort is what you use when you need stability or a guaranteed `O(n log n)`. Timsort,
which Python uses and Java uses for objects, is a merge sort that looks for runs that are
already in order before it starts merging. Merging reads its input front to back, which
also makes merge sort the natural way to sort linked lists and files too large for memory.
