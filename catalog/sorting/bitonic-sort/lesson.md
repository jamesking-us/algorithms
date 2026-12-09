## The idea

Every other sort in this module decides what to compare next by looking at the results so
far. Bitonic sort does not. For a given `n` it compares the same pairs of positions, in the
same order, whatever the values are. The only thing that depends on the data is whether
each pair is swapped. Such a fixed plan is called a **sorting network**, and each of its
compare-and-swap steps a **comparator**.

The plan is built from one shape. A sequence is **bitonic** if it rises and then falls (or
falls and then rises): on screen, a mountain or a valley of bars. A bitonic sequence can be
sorted with very little thought:

- compare each value in the first half with the value half a block further on, and swap them
  if they are in the wrong order;
- now every value in one half is no larger than every value in the other, and each half is
  again bitonic, at half the size. Do the same to each half.

That is `bitonic_merge`, and the bracket labelled `bitonic sequence` shows the block it is
working on. The sort uses it in stages, announced in the captions. Stage 1 sorts pairs,
alternately into rising and falling order, so that each four values form a mountain. Stage 2
merges those into sorted blocks of four, again alternately rising and falling, so that each
eight form a mountain. The last stage merges the whole array, rising.

`n` must be a power of two.

## Why it works

The claim to check is the one about halves: after comparing position `i` with position
`i + half` across a bitonic block, the smaller values are all in one half, and both halves
are bitonic.

There is a shortcut for proving things about networks, the **zero-one principle**: if a
network sorts every sequence of 0s and 1s, it sorts every sequence. (If it failed to put
some `x` before some larger `y`, replace every value below `y` by 0 and the rest by 1: every
comparator behaves the same, and the network fails on that input too.) A bitonic sequence
of 0s and 1s is just 0s, then 1s, then 0s, or the reverse, and for that shape the claim is
easy to check by sliding the block of 1s around: one half comes out all 0s or all 1s, and
the other half holds whatever is left, still in one block.

The alternating directions in the earlier stages exist only to manufacture bitonic blocks
for the next stage.

## Cost

The number of comparators depends on `n` alone:

**(n / 4) · log₂ n · (log₂ n + 1)**

That is 24 for 8 values and 80 for 16 (**Random, 16 values** takes four stages). The
variable `comparators` shows it before the sort starts, and the comparison count under
Operations ends on exactly that number every time.
Choose **Already sorted: the same 24 comparisons**: the network still makes all 24, and
swaps 10 pairs, because the early stages turn half of the blocks to face downwards before
the last stage turns everything back. **Reversed** makes the same 24 with 14 swaps, and
**Random, 8 values** the same 24 with 11.

Merge sort needs 12 comparisons for those sorted 8 values and 17 for the random ones. That
is the price of not looking: `O(n log² n)` instead of `O(n log n)`, about five times as many
comparisons at a million values.

What it buys is that comparators which touch different positions can run at the same time.
Within one merge, all the comparisons at one distance are independent, and so are different
blocks. Stage `k` is therefore `k` layers of `n / 2` simultaneous comparators, and the whole
network is `log₂ n · (log₂ n + 1) / 2` layers deep: 6 for 8 values, 10 for 16, 210 for a
million. Here the comparators are played one after another, block by block.

## Pitfalls

- **Lengths that are not a power of two.** Pad with values larger than any real one, or use
  a variant of the network built for any length.
- **Forgetting the directions.** Sorting every block upwards in the early stages gives
  blocks that rise and rise again, which is not bitonic, and the next merge fails. (The
  alternative is to compare mirror positions in the first step of each merge; then every
  comparator points the same way.)
- **Expecting stability.** Comparators swap values far apart; equal values can change order.
- **Using it as an ordinary sort.** On one processor it does more work than merge sort or
  quicksort and gains nothing.
- **A comparator with a branch.** Code meant to run in constant time must compute the
  smaller and the larger and store both, with no `if`. A conditional swap like the one here
  still reveals the data through its timing.

## In practice

Ken Batcher published the network in 1968, as a design for sorting hardware. It is used
where its two properties pay.

**Parallel hardware.** A fixed plan with no decisions maps directly onto wires: hardware
sorters, graphics processors (the earliest general-purpose GPU sorts were bitonic), and the
vector instructions of ordinary processors, where fast library sorts finish their small
ranges with a few sorting-network steps, each comparing many pairs at once.

**Code that must not leak.** Because the sequence of memory accesses and comparisons is
fixed, an observer who can measure time or watch memory learns nothing about the values.
Cryptographic libraries sort secret data with networks for that reason, as do protocols that
compute on encrypted or shared data.

Networks with fewer comparators exist: Batcher's own odd-even merge sort is a little
smaller, and there is a construction with only `O(n log n)` comparators whose constant is
too large to use. For the sizes people build, Batcher's networks remain the practical ones.
