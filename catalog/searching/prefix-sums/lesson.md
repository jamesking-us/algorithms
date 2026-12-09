## The idea

Adding up `values[lo .. hi]` element by element costs `hi − lo + 1` reads. If the same array is
asked many such questions, do the adding once: `prefix[i]` holds the sum of the first `i`
values, with `prefix[0] = 0`. Then every range sum is one subtraction:

`values[lo] + … + values[hi] = prefix[hi + 1] − prefix[lo]`.

In **Range sums**, watch `prefix` grow below the values, each entry the one before plus one
value. Each query then brightens its range in `values` and reads just the two entries of
`prefix` under the pointers `hi + 1` and `lo`.

The **difference array** is the same idea run backwards. It stores `difference[i] = values[i] −
values[i − 1]`, so the values are the prefix sums of the differences. Adding `delta` to a whole
range `lo .. hi` then changes only two differences: `+delta` at `lo`, where the rise starts, and
`−delta` at `hi + 1`, where it ends. One pass of prefix sums turns the differences back into
values. **Range updates with a difference array** applies four updates this way.

**Rectangle sums in a table** does the same in two dimensions. `prefix[r][c]` is the sum of the
top-left `r` rows and `c` columns of the table, and the sum of any rectangle comes from four of
its corners: one large block, minus the strip above, minus the strip to the left, plus the
corner that was subtracted twice. The rectangle lights up in the table, the two corners added
in orange and the two subtracted in grey in `prefix`.

## Why it works

`prefix[hi + 1]` is the sum of `values[0 .. hi]` and `prefix[lo]` the sum of `values[0 .. lo −
1]`. Their difference is exactly `values[lo .. hi]`. The extra zero at the front makes `lo = 0`
need no special case.

For the difference array, adding `delta` at `lo` raises every prefix sum from `lo` on, and
subtracting it at `hi + 1` cancels that from `hi + 1` on: only `lo .. hi` rise. Updates simply
add up, so their order does not matter.

In two dimensions, the four corners are inclusion and exclusion: the block above the rectangle
and the block to its left overlap in the top-left corner, which was subtracted twice and is
added back once. Building the table uses the same rule in reverse.

## Cost

| | Build | Per query or update |
|---|---|---|
| Prefix sums | `O(n)` | `O(1)` query |
| Difference array | `O(n)` to rebuild the values | `O(1)` update |
| 2-d prefix sums | `O(rows · cols)` | `O(1)` query |

Each costs `O(n)` extra memory (one more slot than the array, for the leading zero or the
trailing difference). With **Negative values** nothing changes: subtraction does not care about
signs.

## Pitfalls

- **Off by one.** The prefix array has `n + 1` entries. Mixing up "sum of the first `i`" and "sum
  up to index `i`" is the usual bug.
- **Static data only.** One change to `values` invalidates every later entry of `prefix`. If
  queries and updates interleave, use a Fenwick tree or a segment tree, which do both in
  `O(log n)`.
- **The slot after the end.** An update that reaches the last element writes to `difference[n]`,
  so the difference array needs `n + 1` slots too.
- **Signs in two dimensions.** Plus, minus, minus, plus: forgetting to add the shared corner back
  is the classic mistake.
- **Overflow.** Totals grow with `n`; use a wide integer type for long arrays.

## In practice

`itertools.accumulate` in Python, `std::partial_sum` and `std::inclusive_scan` in C++,
`numpy.cumsum`, and `Arrays.parallelPrefix` in Java all compute prefix sums. In computer
graphics the 2-d table is called a summed-area table or integral image: it gives box blurs of any
size at constant cost per pixel and made the Viola–Jones face detector fast. On GPUs, the
parallel prefix sum (scan) is a basic building block for sorting and for compacting arrays.
