## The idea

The values rise to a single peak and then fall. There is no target to compare with, so
compare two positions with each other: `m1`, a third of the way in from the left, and `m2`, a
third of the way in from the right.

If `a[m1]` is smaller than `a[m2]`, the peak cannot be at `m1` or to its left, so that third
is discarded. Otherwise the peak cannot be at `m2` or to its right. Repeat until one position
is left.

On screen, `m1` and `m2` light up together for each comparison, and then one end of the
bright range is cut off. The last bright bar is the peak and turns orange.

## Why it works

The statement that stays true: **the peak is somewhere in `lo .. hi`.**

Suppose `a[m1] < a[m2]`. If the peak were at `m1` or to its left, both positions would be on
the falling side, and `a[m1]` would be the larger one. It is not, so the peak is to the right
of `m1`, and `lo = m1 + 1` is safe.

Otherwise `a[m1] >= a[m2]`. If the peak were at `m2` or to its right, both positions would be
on the rising side and `a[m1]` would be smaller. So the peak is to the left of `m2`, and
`hi = m2 - 1` is safe.

Both arguments need the values to be **strictly** increasing and then strictly decreasing.

## Cost

Each round makes one comparison and keeps about two thirds of the range, so there are about
`log₁.₅ n ≈ 1.7 log₂ n` comparisons: 5 for the inputs here. A scan for the largest value
takes `n - 1`.

There is a cheaper way on an array. Compare `a[mid]` with its neighbour `a[mid + 1]` and keep
the half that lies uphill: that is a binary search, with about `log₂ n` comparisons.

## Pitfalls

- **Flat stretches.** If two equal values are compared, nothing says which side the peak is
  on, and the search may discard it. `[1, 2, 2, 2, 2, 2, 3]` is enough to go wrong.
- **More than one peak.** The result is then not guaranteed to be the highest one.
- **Updating with `lo = m1` or `hi = m2`.** When fewer than four positions are left, `m1` is
  `lo` and `m2` is `hi`, and the range stops shrinking. The `+ 1` and `- 1` prevent that.
- **Using it to look up a value in sorted data.** Splitting in three there costs more
  comparisons than binary search, not fewer.

## In practice

Ternary search is used on functions more than on arrays: to find the best value of a
parameter when the cost curve has a single peak or valley and no derivative is available.
Golden-section search is the refined version; it places the two probes so that one of them
can be reused in the next round. For a peak in an array, the binary search on neighbours
described above is the better tool.
