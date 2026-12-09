## The idea

To find the value that sorting would put at index `k`, you do not have to sort. Partition the
range once, exactly as quicksort does: the pivot lands in its final position `p`. If `p` is
`k`, the pivot is the answer. Otherwise the answer is on the side of the pivot that contains
`k`, and the other side is never looked at again. Quicksort would go on to sort both sides;
quickselect follows only one.

Here `k` counts from 0, so `k = 0` asks for the smallest value. Watch the pointer `k`: it
never moves. Each partition puts one pivot in place (pink, then green), and the bright range
shrinks to the side of it that still contains `k`.

## Why it works

Around the bright range `lo .. hi` two statements hold:

- every value to the left of `lo` is no larger than any value in the range;
- every value to the right of `hi` is no smaller than any value in the range.

So sorting the whole array would move values around only *within* the three parts, never
between them, and the value that belongs at index `k` is already somewhere in the range.
A partition splits the range into three parts of the same kind, and keeping the part that
contains `k` keeps both statements true. When the pivot lands on `k`, or the range is down to
the single position `k`, the value there is the answer.

## Cost

| Case | Comparisons | When |
|---|---|---|
| Best | `n - 1` | The first pivot lands on `k` |
| Average | between about `2n` and `3.4n` | Random order; the median is the most expensive |
| Worst | `n(n-1)/2` | Every pivot is the smallest or largest value left |

The average is linear because the ranges shrink geometrically: roughly `n + n/2 + n/4 + …`.

Choose **Smallest of a sorted array**. The last element of a sorted range is its largest, so
each partition removes just one bar: 66 comparisons for 12 values, the same as quicksort's
worst case.

## Pitfalls

- **Sorted input with a fixed pivot.** Use a random pivot or the median of three. The median
  of medians rule guarantees linear time, at the price of being slower on ordinary input.
- **Many equal values.** Choose **Few distinct values**: this two-way partition peels equal
  values off one at a time. Three-way partitioning stops as soon as `k` falls among the
  values equal to the pivot.
- **It rearranges the array.** Work on a copy if the original order matters.
- **Counting from 0 or from 1.** "The 3rd smallest" is `k = 2` here.

## In practice

C++ has `std::nth_element`, typically implemented as introselect: quickselect that switches
to a safer method when its pivots keep turning out badly. NumPy's `numpy.partition` uses
introselect too. Where no selection routine is at hand, sorting and indexing is the usual
substitute: `O(n log n)`, but one line.

Selection gives more than one value. When it finishes, everything left of `k` is no larger
than `a[k]` and everything right of it is no smaller, so the `k` smallest values have been
gathered at the front, in no particular order. Medians, percentiles and "top 10" queries all
use this.
