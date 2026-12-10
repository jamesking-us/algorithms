## The idea

Like bitonic sort, this is a **sorting network**: for a given `n` it compares the same pairs of
positions in the same order, whatever the values are, and only the swaps depend on the data.
Each compare-and-swap step is a **comparator**: it puts the smaller of two positions' values
first.

The network is merge sort with a merge that never looks at the data. Sorted runs of length 1
are merged into runs of 2, then 4, then 8, and so on. Batcher's **odd-even merge** combines
two sorted runs like this:

- merge the values at even positions of both runs, and separately the values at odd positions
  (recursively, with the same trick);
- then one last layer of comparators between neighbours fixes what is left.

Unrolled, the merge of two runs of length `w` becomes a sequence of **layers**. The first
compares each value with the one `w` further on, across the middle. Each later layer compares
values half as far apart, `w/2`, `w/4`, ..., 1, and leaves out the first and last few of the
block. The captions announce each layer, and the bracket `merge` shows the pair of runs being
merged. Within a layer no two comparators share a position, so hardware could do them all at
once; here they are played one after another.

`n` must be a power of two.

## Why it works

The **zero-one principle** says a comparator network sorts every input if it sorts every
input of 0s and 1s. (If it put some `x` after a smaller `y`, replace each value by 0 if it is
below `x` and 1 otherwise; every comparator acts the same way, and the 0/1 input comes out
unsorted too.) Choose **Zeros and ones** to watch the 1s settle to the right.

For 0s and 1s the merge is easy to check. Two sorted runs are some 0s followed by some 1s.
Their even positions hold about half of each run's 0s, and so do their odd positions: if the
runs hold `a` and `b` zeros, the evens get `⌈a/2⌉ + ⌈b/2⌉` of them and the odds
`⌊a/2⌋ + ⌊b/2⌋`. The two counts differ by 0, 1 or 2. After the evens and odds are each
sorted and interleaved, the result is sorted except possibly for one pair of neighbours, a 1
just before a 0, and the last layer of neighbour comparisons swaps exactly that pair.

## Cost

The size of the network depends on `n` alone: for `n = 2^p` it has
`(p² − p + 4) · 2^(p−2) − 1` comparators, which is 19 for 8 values and 63 for 16. The variable
`comparators` shows the number before the sort starts, and the comparison count ends on it
every time: **Reversed: the same 19 comparisons** makes 12 swaps, **Random, 8 values** 11.
Bitonic sort needs 24 and 80 comparators for the same sizes, so odd-even mergesort is the
smaller of Batcher's two networks.

Both are `O(n log² n)` comparators and `log₂ n · (log₂ n + 1) / 2` layers deep: 6 layers for 8
values, 10 for 16. On one processor that is more work than an ordinary merge sort; in parallel
hardware the depth is what counts, and `O(log² n)` steps sort the whole array.

## Pitfalls

- **Lengths that are not a power of two.** Take the network for the next power of two and drop
  every comparator that touches a position past the end: that is the same as padding with values
  larger than any real one, so it still sorts. The loop bounds here already drop them, but the
  `comparators` formula assumes a power of two.
- **Comparing across runs that are not being merged.** A comparator belongs to a layer only if
  both its positions lie in the same pair of runs; the test `lo / (2w) == hi / (2w)` keeps the
  network from reaching across blocks.
- **Expecting stability.** Comparators exchange values far apart; equal values can change order.
- **A data-dependent branch.** For constant-time code, compute the minimum and maximum and
  store both rather than swapping inside an `if`.

## In practice

Ken Batcher described both the odd-even merge network and the bitonic network in 1968. The
odd-even network uses fewer comparators, the bitonic one has a more regular wiring that is
easier to lay out, and both are used in hardware sorters, GPU sorting kernels and SIMD code
that sorts small blocks inside a register. Because the comparisons do not depend on the data,
networks are also how secret data is sorted in cryptographic and privacy-preserving
computation. The best known networks for small fixed sizes (for 16 inputs, 60 comparators) were
found by hand and by computer search, and sorting-network kernels for sizes up to a few dozen
are found in fast library sorts.
