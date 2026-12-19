## The idea

A Fenwick tree, or binary indexed tree, answers "what is the sum of the first `i` values?"
for an array that keeps changing. Both the question and a change to one value take
`O(log n)`, and the whole structure is one array the same length as the data.

Each cell of that array holds the sum of a **block** of consecutive values that ends at the
cell's own index. How long the block is depends on the index written in binary: it is as
long as the lowest 1-bit of the index is worth.

- An odd index ends in 1, so its block has length 1: `tree[5]` is just `values[5]`.
- 6 is `110` in binary. Its lowest 1-bit is worth 2: `tree[6] = values[5] + values[6]`.
- 8 is `1000`. Its lowest 1-bit is worth 8: `tree[8]` is the sum of `values[1..8]`.

For this to work, indices start at 1. Slot 0 of both rows is unused and greyed out.

On screen, `values` is above and `tree` below, index under index. The bracket `block` under
`values` shows which values the tree cell in use covers, and the Variables panel shows `i`
in binary with its lowest set bit.

There are two walks, and they are mirror images:

- **Prefix sum to `i`:** add `tree[i]`, remove the lowest set bit from `i`, and repeat until
  `i` is 0. Each step lands on the block that ends just where the previous one began. In
  **Build over eight values, then three prefix sums**, 7 is `0111` and its sum is three
  cells: the blocks 7 to 7, 5 to 6 and 1 to 4. 8 is `1000` and needs one cell. 5 is `0101`
  and needs two.
- **Add to `values[i]`:** add the same amount to `tree[i]`, add the lowest set bit to `i`,
  and repeat while `i` is within the array. Each step lands on the next longer block that
  contains the one before. In **A point update climbs through the blocks that contain it**,
  adding at index 3 touches cells 3, 4 and 8, and adding at index 1 touches 1, 2, 4 and 8,
  the longest walk eight values allow.

The sum of any range is one prefix sum less another. In **A range sum is the difference of
two prefix sums**, the cells that are added are marked *Answer* and the cells that are
subtracted *Ruled out*.

## Why it works

Write `i` in binary. Its 1-bits cut the prefix `1..i` into blocks, the largest first:
7 = 4 + 2 + 1 is a block of four ending at 4, a block of two ending at 6 and a block of one
ending at 7. Those are exactly the blocks of cells 4, 6 and 7, and the prefix walk visits
them from the right: 7, then 7 without its lowest bit, which is 6, then 4. The blocks do
not overlap and they cover the prefix. There is one step for each 1-bit of `i`, so at most
`log₂ n + 1` steps.

An update must reach every cell whose block contains position `i`. Adding the lowest set bit
to an index clears that bit and carries into a higher one, so the new index has a larger
lowest bit: a longer block, ending later, that reaches back past `i`. No cell in between
covers `i`. The lowest bit at least doubles at every step, so again there are at most
`log₂ n + 1` steps.

The expression `i & -i` isolates the lowest set bit. Negating a number in two's complement
flips every bit above its lowest 1-bit and keeps that bit and the zeros below it, so the two
numbers have only that one bit in common.

The build uses the same parent rule. Every cell starts with its own value. Then, in rising
order, each cell is added into cell `i + (i & -i)`, the next block that contains it. By the
time a cell is passed on it is complete, because everything that feeds it has a smaller
index.

## Cost

| | Sum of a range | Change one value |
|---|---|---|
| Plain array | O(n) | O(1) |
| Array of prefix sums | O(1) | O(n) |
| Fenwick tree | O(log n) | O(log n) |

Building takes `O(n)`. Calling the update once per value would also build the tree, in
`O(n log n)`.

The tree needs `n + 1` cells, no more than the data. A segment tree answers the same
questions with two to four times the memory and more code. What it gives in return is
generality: a Fenwick tree gets a range by subtracting one prefix from another, so it needs
an operation that can be undone. Sums, counts and exclusive-or qualify. Minimum and maximum
do not.

## Pitfalls

- **Index 0.** `0 & -0` is 0, so a walk that starts at 0 never moves, and an update there
  loops for ever. Keep the tree 1-based and convert at the interface if callers count
  from 0.
- **Update adds, it does not set.** To store a new value, add the difference from the old
  one. That needs the old value, which is why this implementation keeps `values`.
- **`lo - 1`, not `lo`.** The range `lo..hi` is the prefix to `hi` less the prefix to
  `lo - 1`. Subtracting the prefix to `lo` drops `values[lo]`.
- **Mixing the two loops.** A query steps down with `-=` until `i` is 0; an update steps up
  with `+=` while `i <= n`. Swapping the bounds or the signs gives a loop that still ends,
  with wrong sums.
- **Overflow.** The last cells hold sums of large parts of the array and may need a wider
  type than the values.

## In practice

Peter Fenwick introduced the structure in 1994 for data compression: an arithmetic coder
needs cumulative frequencies of symbols while the counts change with every symbol read.

The same shape of problem turns up often. Counting inversions in a sequence, ranking a score
among scores that keep arriving, and finding the k-th smallest of a changing set are all
prefix sums over a table of counts. A two-dimensional version, a Fenwick tree of Fenwick
trees, gives sums over rectangles.

None of the eight languages here has one in its standard library. It is about ten lines, and it
is usually written where it is needed.
