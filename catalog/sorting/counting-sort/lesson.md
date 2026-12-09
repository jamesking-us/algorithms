## The idea

When the values are small non-negative integers, there is no need to compare them. Count how
many times each value occurs. From the counts, work out where each value's block starts in
the sorted order. Then put every value straight into its place.

There are three rows on screen: the input `a`, the array `count` with one entry per possible
value, and `output`. The captions announce four steps:

1. **Count.** For each value `v` in `a`, add one to `count[v]`.
2. **Starting positions.** Replace each count by the number of values that are smaller. That
   is the position where the block of `v`s begins.
3. **Place.** For each value in `a`, left to right, write it at `count[v]` in `output` and
   add one to `count[v]`. Every bar written is final and turns green.
4. **Copy back** into `a`.

The Operations panel shows reads and writes only: no two values are ever compared.

## Why it works

After step 2, `count[v]` is the number of values smaller than `v`, which is exactly where the
first `v` belongs. During step 3, `count[v]` is always the next free position in the block
of `v`s.

Equal values are placed in the order they are met, left to right, so they keep their order:
the sort is **stable**. That matters when each value carries other data with it, and it is
what lets radix sort use counting sort for each digit.

## Cost

With `n` values in the range `0..k`: three passes over the values and one over the `k+1`
counts, so `O(n + k)` time and `O(n + k)` extra memory. The order of the input does not
matter: **Already sorted** does exactly the same work as **Random digits**.

Choose **Few values, wide range**. Eight values need 25 counters, and most of the second
step is spent on counters that are zero. When `k` is much larger than `n`, counting sort
wastes both time and memory.

## Pitfalls

- **Values outside the range.** A negative or too-large value indexes outside `count`.
  Subtract the smallest value first if the range does not start at 0.
- **`k` counters instead of `k+1`.** The range `0..k` has `k+1` values.
- **Mixing two versions.** Another common version turns the counts into end positions and
  places the values right to left. Either is stable; half of one with half of the other is
  not.
- **Rebuilding the output from the counts alone.** Writing `count[v]` copies of each `v`
  sorts bare numbers, but loses whatever data travelled with them.

## In practice

Counting sort is used when the keys are bytes, characters, grades or other small codes, and
as the inner step of radix sort. The `n log n` lower bound for sorting applies only to
algorithms that work by comparing values, which is how counting sort gets under it.
