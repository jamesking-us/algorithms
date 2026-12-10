## The idea

A **peak** is a value no smaller than its neighbours: in a row, `a[i] >= a[i-1]` and
`a[i] >= a[i+1]`, where a missing neighbour at either end counts as smaller. Every non-empty
row has one (the maximum is a peak), but finding the maximum means reading everything. Finding
*some* peak is cheaper, because a single comparison tells you which way is uphill.

**In a row.** Compare `a[mid]` with `a[mid+1]`. If the slope rises, `a[mid] < a[mid+1]`, then
walking right from `mid` you keep climbing or eventually come down, and either way you pass a
peak before the end: keep the right part. If it falls or is level, a peak lies at `mid` or to
its left: keep the left part including `mid`. The bracket `search` shrinks, the discarded
values turn grey, and the last value left is a peak.

**In a grid.** Inputs with a table of `heights` use the same idea on columns. Take the middle
column and find its largest value, the cell marked `active`. It is no smaller than anything
above or below it, so only its left and right neighbours can spoil it. If the left neighbour
is larger, a peak lies in the columns to the left; if the right one is, to the right;
otherwise the cell is a peak. Each step throws away half of the columns, shown in grey.

## Why it works

**Row.** Two statements stay true: **either `lo` is 0 or `a[lo-1] < a[lo]`**, and **either `hi`
is the last position or `a[hi] >= a[hi+1]`.** Both hold at the start. If `a[mid] < a[mid+1]`,
the new `lo` is `mid+1` and its left neighbour `a[mid]` is smaller; otherwise the new `hi` is
`mid` and `a[mid] >= a[mid+1]`. When `lo == hi`, the two statements say that this one value is
no smaller than either neighbour: a peak.

**Grid.** The search remembers the columns it discarded, and the invariant is: **the largest
value in the remaining columns is larger than every value in the columns next to them.** It
holds because a column was dropped only when a cell beside it, in the remaining part, beat the
dropped column's largest value. The global maximum of the remaining columns is therefore a
peak of the whole grid, so a peak exists in them; and when the middle column's largest value
beats both its neighbours, it is no smaller than anything around it, which is a peak directly.

## Cost

**Row:** one comparison per step, halving the range: `⌈log₂ n⌉` comparisons. **A row with
several peaks** has 24 values and takes 5; it finds the peak 66 at position 19, not the highest
peak, 71, at position 14. **Always rising: the peak is the last value** takes 4 steps for 16
values and ends at the right edge.

**Grid:** each step reads a whole column (`rows` values) and halves the columns, so
`O(rows · log cols)` reads. **A grid with one hill** reads columns 3, 5 and 6 of 8, and stops on
the top of the hill. **A grid with several hills** heads left and finds the 42 in the corner,
not the highest value, 52.

## Pitfalls

- **Expecting the highest peak.** The search finds *a* peak, a local maximum. The global
  maximum needs every value to be read.
- **Comparing with the wrong neighbour.** In the row, compare `a[mid]` with `a[mid+1]` and use
  `lo < hi` as the loop test; then `mid+1` always exists.
- **Plateaus.** Equal neighbours count as a peak under `>=`. With a strict definition
  (`>`) there may be no peak at all, for example in a constant row, and binary search cannot
  help.
- **The tempting 2D shortcut.** Deciding the direction from a 1D peak of the middle column,
  found by binary search, instead of the column's *maximum*, can lead to a cell that is not a
  peak of the grid: the argument needs the chosen cell to beat everything in its column.

## In practice

Peak finding opens MIT's 6.006 *Introduction to Algorithms* course as the first example of
divide and conquer. The 1D search is the core of searching unimodal data: finding the turning
point of a function sampled in an array, the maximum of a bitonic sequence, or the best
setting of a parameter whose quality rises and then falls. The 2D column method is a simple
`O(rows log cols)` algorithm; a cleverer one that alternates between rows and columns finds a
peak in `O(rows + cols)`. Continuous versions of the idea are hill-climbing and gradient
ascent, which also settle for a local maximum.
