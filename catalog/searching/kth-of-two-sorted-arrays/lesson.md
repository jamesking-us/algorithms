## The idea

Two arrays `a` and `b` are sorted, and we want the `k`-th smallest value of the two together:
for example the median of all 18 values, `k = 9`. Merging them would find it after `k` steps.
Instead, look `k/2` values into each array, at the pointers `probe`, and compare the two
values there.

Say `a`'s probe value is the smaller (or they are equal). Then every value of `a` up to and
including the probe is **too small to be the `k`-th**: they can be discarded, and `k` drops by
however many were thrown away. If `b`'s is smaller, discard from `b` instead. Each round throws
away about half of what remains of `k`, so `k` shrinks quickly, shown in the variable `k`.

The search ends in one of two ways, announced in the caption:

- one array is **used up**: the answer is simply the `k`-th value left in the other;
- **`k` is 1**: the answer is the smaller of the two front values.

Either way the answer is marked. The bracket `candidates` on each array covers the values still in
play; discarded values turn grey.

## Why it works

Suppose `a[p] <= b[q]`, where `a[i..p]` and `b[j..q]` are the parts looked at, with at most
`k/2` values each. Which remaining values can come before `a[p]` in the merged order? Only
`a[i..p-1]`, and values of `b` smaller than `a[p]`, which are all in `b[j..q-1]` because
`b[q] >= a[p]`. That is at most `k/2 − 1 + k/2 − 1 <= k − 2` values. So `a[p]` is at most the
`(k−1)`-th smallest, and so is everything before it: none of `a[i..p]` is the `k`-th smallest.
Discarding them and subtracting their number from `k` leaves the same answer to find.

If an array is shorter than `k/2`, the probe stops at its last value; the argument is the same,
with fewer values discarded.

## Cost

Each round discards at least half of `k` from one array, unless an array runs out first, so
there are `O(log k)` rounds, each with two reads and one comparison: `O(log(m + n))` at worst.
**The median of 18 values (k = 9)** takes four rounds, then `k` is 1. **a runs out first**
discards all of `a` in one round and reads the answer straight from `b`. **The largest value
(k = 18)** discards all eight values of `a` at once.

Merging up to the `k`-th value takes `O(k)` steps; for the median of two arrays of a million
values each, that is a million steps against about twenty rounds.

## Pitfalls

- **Discarding the wrong amount.** Subtract the number of values actually discarded, `p − i + 1`,
  which is less than `k/2` when the array is short.
- **Probing past the end.** Clamp the probe to the array's last value.
- **Ties.** When the two probe values are equal, discarding from either side is safe; pick one
  side consistently.
- **Off-by-one in `k`.** Here `k` counts from 1. With `k = 1` the probes would look at no values
  at all, which is why it is a separate case.
- **The median of an even total.** It is the average of the `(n/2)`-th and `(n/2 + 1)`-th
  values; either run the search twice or extend it to return both.

## In practice

"Median of two sorted arrays" is a well-known interview problem, and this halving of `k` is its
standard solution. A variant binary searches only on the shorter array for the cut position
and runs in `O(log min(m, n))`. The same idea appears in databases and distributed systems that
need a quantile of data split across sorted shards: each shard is probed, and the parts that
cannot contain the answer are dropped without being read.
