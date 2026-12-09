## The idea

If the values are integers from a small range, give every possible value a hole of its own.
Drop each value into its hole, then visit the holes from the smallest value to the largest and
take the values out. They come out sorted, and no two values are ever compared.

The captions announce three steps:

1. **Find the range.** One pass finds `min` and `max`; there are `max - min + 1` holes, shown
   as the row of buckets `holes`.
2. **Drop.** Value `v` goes into hole `v - min`, shown as the variable `hole`.
   Hole 0 is for the smallest value, so the range need not start at 0: **Negative values**
   runs from -5 to 4 in holes 0 to 9.
3. **Take out.** Each hole is examined in turn, and its values are written back into the
   array, first in first out. Every value written is final and turns green.

## Why it works

All values in hole `h` equal `min + h`, so emptying the holes in increasing `h` writes the
values in increasing order. Values in one hole leave in the order they arrived, so equal
values keep their order: the sort is **stable**, which matters when each value is the key of
a larger record that travels with it.

Pigeonhole sort is counting sort's twin. Counting sort keeps only a count per value and
computes where each block starts; pigeonhole sort keeps the values themselves in the holes.
That costs memory for `n` entries, but moves whole records without a second pass.

## Cost

With `n` values and `k = max - min + 1` holes: two passes over the values, one visit to each
hole, and one write per value, so `O(n + k)` time and `O(n + k)` memory, whatever the order
of the input.

| Input | Values | Holes | Holes left empty |
|---|---|---|---|
| **Few distinct values** | 16 | 4 | 0 |
| **Random, values 30 to 39** | 12 | 10 | 1 |
| **Negative values** | 10 | 10 | 2 |
| **Few values, wide range** | 8 | 20 | 13 |

Choose **Few values, wide range**. Eight values from 0 to 19 need 20 holes, and most of the
last step is spent visiting holes that are empty. When `k` is much larger than `n`, the range
and not the number of values decides the cost: sorting a hundred 32-bit integers this way
would need four billion holes.

## Pitfalls

- **Assuming the range starts at 0.** Subtract `min`, or negative values index outside the
  holes and a range like 1000 to 1009 wastes a thousand holes.
- **Taking values out last in, first out.** Using each hole as a stack still sorts bare
  numbers but reverses equal keys, so the sort is no longer stable.
- **Using it on a wide range.** Check `k` against `n` first; if the range is large, use a
  comparison sort, bucket sort or radix sort.

## In practice

Pigeonhole sort suits keys from a small, known range with records attached: exam marks from 0
to 100, days of the month, priorities. In code it is often a list of lists indexed by key.
Bucket sort generalises it by letting a bucket cover several values and sorting inside each
bucket, and radix sort applies it one digit at a time to make wide ranges affordable.
