## The idea

Pick one value, the **pivot**. Sweep the rest of the range once, moving every value smaller
than the pivot to the left. Drop the pivot just after them. It is now in its final position:
everything to its left is smaller, everything to its right is not. Sort the two sides the
same way.

Watch the pink bar. Each call to `partition` puts exactly one pivot in place (it turns
green) and never touches it again.

## Why it works

During `partition`, with `i` the next free slot on the left and `j` the value being examined:

- everything in `lo .. i-1` is smaller than the pivot;
- everything in `i .. j-1` is at least the pivot.

Each loop step keeps both true. When `j` reaches the pivot, swapping the pivot into slot `i`
makes the whole range satisfy the same two statements, with the pivot between them.

## Cost

| Case | Comparisons | When |
|---|---|---|
| Best, average | about `1.39 n log₂ n` | Pivots land near the middle |
| Worst | `n(n-1)/2` | Every pivot is the smallest or largest value left |

Choose the **Already sorted** input and watch the call stack: taking the last element as the
pivot of a sorted range splits it into "everything else" and "nothing", so the recursion goes
`n` deep and the work is quadratic. That is the price of this simple pivot rule.

## Pitfalls

- **Sorted or reversed input with a fixed pivot.** Use a random pivot or the median of three.
- **Many equal values.** Two-way partitioning puts all the duplicates on one side. Three-way
  partitioning groups them in the middle and skips them.
- **Deep recursion.** Recurse into the smaller side first and loop on the larger one to keep
  the stack at `O(log n)`.
- **It is not stable.** Equal values can change their relative order.

## In practice

Nobody ships plain quicksort. C++ `std::sort` and .NET `Array.Sort` use introsort: quicksort
that switches to heapsort when the recursion gets too deep, and to insertion sort for small
ranges. Java sorts primitives with a dual-pivot quicksort. Python and Java sort objects with
Timsort, a merge sort, because they need stability.
