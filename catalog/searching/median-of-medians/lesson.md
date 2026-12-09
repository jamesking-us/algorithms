## The idea

[Quickselect](../quickselect/) finds the value that sorting would put at index `k` by
partitioning around a pivot and keeping the side that contains `k`. It is linear when the
pivots split the range reasonably and quadratic when they do not. Median of medians is the
same algorithm with one change: a pivot rule that cannot choose badly.

One round has four steps. Follow them in **Three groups of five**:

1. **Groups.** Cut the range into groups of five and sort each one by insertion sort. The
   bracket `group` shows the one being sorted. The middle value of a sorted group is its
   median, and it turns orange.
2. **Medians.** Swap the medians to the front of the range, where the bracket
   `row of medians` marks them.
3. **Pivot.** Find the median of that row. This is a selection problem a fifth of the size,
   and it is solved by the algorithm itself: a second `select` appears on the call stack.
4. **Partition.** The pivot is parked at the right end (pink) and every other value is
   compared with it. The caption reports the split, the pivot turns green in its final
   position, and `select` is called on the side that contains `k`.

A range of five values or fewer is simply sorted. As in quickselect, `k` counts from 0 and
the pointer `k` never moves.

## Why it works

That the answer is correct has nothing to do with the pivot rule: any pivot gives a valid
partition, and the argument is the one given for quickselect. What the rule adds is a
promise about where the pivot lands, and the promise can be read off the picture.

Choose **Median of 25 values** and stop at step 83, when the fifth group has been sorted.
There are five staircases, each with an orange bar in the middle: 17, 33, 53, 30 and 59.
The pivot will be the median of the orange bars, 33. Nothing has been compared with it yet,
but a good deal is already known:

- Three orange bars are no larger than the pivot: 17, 30 and 33 itself. In each of their
  staircases the two bars to the left of the orange one are smaller still: 2 and 9, 7 and
  19, 8 and 28. That is 8 values that must be smaller than the pivot.
- Three orange bars are no smaller than the pivot: 33, 53 and 59. The two bars to the right
  of each are larger still. That is 8 values that must be larger.
- The other 8 values are not pinned down: the top two of a staircase whose median is small,
  the bottom two of one whose median is large.

The count works for any size. Half of the `n/5` medians are no larger than the pivot and
each brings two smaller values with it, so about `3n/10` values are no larger than the
pivot, and at most about `7n/10` can be larger. The same holds the other way round. However
the input is arranged, the side that `select` continues with is at most about seven tenths
of the range.

This input is arranged to reach that limit: all eight free values are larger than 33. The
caption after the partition reads "Pivot 33: 8 of the 25 values are smaller and 16 are
larger". The pivot is the 9th smallest value, a long way from the true median, 50, and
16 of 25 is still under seven tenths.

So one round costs a call on `n/5` values to find the pivot, and leaves a call on at most
`7n/10`. Since `1/5 + 7/10 = 9/10` is less than 1, the two calls together handle at most
nine tenths of what the round itself handled, and the same is true inside each of them.
The total is a geometric series, `n + 0.9n + 0.81n + … = 10n`, and that is the proof of
linear time.

It also explains the five. With groups of three the two calls would be on `n/3` and `2n/3`
values, which add up to `n`: nothing shrinks, and the bound is `O(n log n)`. Five is the
smallest odd group size for which the sum is below 1.

## Cost

Sorting five values takes at most 10 comparisons, so the groups cost at most `2n`. The
partition asks at most two questions of each value (is it smaller than the pivot? is it
larger?), another `2n`. Put into the series, that is at most `40n` comparisons. Measured,
this implementation makes about 9 comparisons per value on 1,000 values in random order.

In **Median of 25 values** the Operations panel shows where they go: 40 comparisons to sort
the five groups, 6 for the median of the row, 40 for the partition. Then the same again on
16 values (42 in all) and on 7 (21), and 6 to sort the last four.

| Input | Median of medians | Quickselect, last value as pivot |
|---|---|---|
| **Three groups of five** | 73 | 23 |
| **Median of 25 values** | 155 | 46 |
| **Smallest of a sorted array** | 44 | 66 |
| **Few distinct values** | 49 | 47 |
| Median of 1,000 values in random order | about 8,800 | about 3,400 |
| Smallest of 1,000 sorted values | 8,048 | 499,500 |

**Smallest of a sorted array** has the same twelve values as the input of that name on the
quickselect page, where every pivot is the largest value left and each partition removes one
bar. Here the first pivot is 56, with 7 values below it and 4 above. Twelve values are
enough for the guarantee to pay; at a thousand the difference is a factor of 60. On ordinary
input it is the other way round: the pivot is better than it needs to be and costs about
three times the work.

Nothing is copied. The extra memory is the call stack, and each call on a side is at most
seven tenths the size of the one before: `O(log n)` frames, never more than 11 in the runs
on 1,000 values above.

## Pitfalls

- **Equal values need a three-way partition.** The guarantee counts values *no larger* and
  *no smaller* than the pivot. A two-way partition puts everything equal to the pivot on one
  side, and with many duplicates that side can be nearly the whole range. Choose
  **Few distinct values**: the five 60s end up together as one green block, `k` is inside
  it, and one partition finishes the search. For 300 equal values this implementation makes
  1,037 comparisons. With equal values sent to the larger side instead, the same code makes
  404,049.
- **Sorting the row of medians.** It looks short, but it holds `n/5` values and sorting it
  costs `O(n log n)`. Its median has to come from `select`.
- **Taking the pivot for the median.** It is only promised to lie in the middle four tenths
  or so. In **Median of 25 values** it is the 9th smallest of 25.
- **Groups of three.** Still correct, no longer linear.
- **Using it where quickselect would do.** A random pivot is almost always good enough and
  costs nothing to choose.

## In practice

Blum, Floyd, Pratt, Rivest and Tarjan published the algorithm in 1973, and it is often
called BFPRT after them. It settled a question: finding the median is strictly easier than
sorting in the worst case, not only on average.

It is rarely the routine that gets called. Quickselect with a random pivot is linear in
expectation with about a third of the comparisons, and no input is bad for it, only an
unlucky run of random numbers. The deterministic bound matters when a time limit must hold
with certainty, or when whoever supplies the data could predict the "random" choices.

Its usual role is the safety net. Introselect, as David Musser described it alongside
[introsort](../../sorting/introsort/), runs quickselect with a cheap pivot rule and switches
to median of medians only when the ranges stop shrinking fast enough: the speed of one with
the bound of the other. Later variants, such as Andrei Alexandrescu's median of ninthers
(2017), cut the constant far enough to compete with the heuristics directly.

It also serves as a building block in other proofs. With a true median available in linear
time, quicksort can be given an `O(n log n)` worst case, at a constant nobody chooses to
pay.
