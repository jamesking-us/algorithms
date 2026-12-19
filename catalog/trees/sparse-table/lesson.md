## The idea

Suppose an array never changes and you will be asked, many times, for the smallest value
between two positions. Scanning the range costs `O(n)` per question. A segment tree answers
in `O(log n)`. A sparse table answers in `O(1)`: two table reads and one comparison, however
long the range, after a build of `O(n log n)`.

The table stores the minimum of every block whose length is a power of two. Row `len 1`
holds the values themselves, row `len 2` the minimum of every pair of neighbours, row
`len 4` the minimum of every four in a row, and so on up to the longest power of two that
fits. The cell in column `i` of row `len 2^k` is the minimum of `values[i .. i + 2^k - 1]`.
A row is shorter than the one above it, because fewer long blocks fit.

On screen, `values` is the data and `sparse` is the table. Each new row is built from the
row above: a block of length `2^k` is two blocks of length `2^(k-1)` side by side, so its
cell is the smaller of two cells already filled. The bracket `block` under `values` shows
the stretch the cell being written stands for.

A query needs one more ingredient, the array `log`, built first: `log[m]` is the largest
`k` with `2^k <= m`. For a range of length `m`, take `k = log[m]`. One block of length
`2^k` starts at the range's left end and another ends at its right end. Together they cover
the range exactly, and since `2^k` is more than half of `m`, they overlap in the middle.
The brackets `left` and `right` show the two blocks, and the two cells read are marked
*Block used*.

In **Ten values: build the table, then three range minimums**, the range 2 to 8 has length
7, so `log[7] = 2` and the blocks are positions 2 to 5 and 5 to 8. The minimum, 1, sits at
position 5, inside both. The range 0 to 9 uses two blocks of length 8 that share six
positions. The range 6 to 7 has length 2, which is a power of two, so both blocks are the
same cell.

## Why it works

The build is correct because of one rule: the minimum of a block is the smaller of the
minimums of its two halves. Row `k - 1` is complete before row `k` begins, so both halves
are always ready.

A query is correct because the two blocks lie inside the range and together cover all of
it. Every value in the range is in at least one block, and no value outside it is in
either. Counting a value twice does no harm, because `min(x, x) = x`. That property, which
is called idempotence, is what makes the overlap free. Sums do not have it: two overlapping
blocks would count the shared values twice.

The `log` table is built from `log[m] = log[m / 2] + 1`, because halving a length removes
exactly one power of two from it. It replaces a floating-point logarithm, which can round
the wrong way for exact powers of two.

## Cost

| Operation | Time |
|---|---|
| Build | O(n log n) |
| Range minimum | O(1) |
| Change a value | O(n) (rebuild the cells that contain it) |

The table has about `log₂ n` rows of at most `n` cells each. **Sixteen values: five rows,
and two blocks of eight that overlap in six** has rows of 16, 15, 13 and 9 cells, plus a
last row with a single cell for the whole array. The extra memory over the array itself is
the price of constant-time queries.

## Pitfalls

- **Using it for sums.** The overlapping blocks count some values twice. For range sums, use
  prefix sums, which are simpler and also `O(1)`, or use a "disjoint" sparse table.
- **Off-by-one block ends.** The second block starts at `hi - 2^k + 1`, not at `hi - 2^k`.
  With both ends of the range included, the block's length must be exactly `2^k`.
- **Computing `log` with floating point.** `floor(log2(8))` can come out as 2.9999… and then
  as 2. An integer table, or the position of the highest set bit, is always right.
- **The wrong number of rows.** Row `k` exists only if `2^k <= n`. One row too many reads
  past the end of the array while building.
- **Changing the data.** One changed value invalidates a cell in every row, about `n` cells
  in all. If the data changes, a segment tree is the right structure.
- **Ties.** **Short ranges, and a minimum that appears twice** asks for the minimum where 1
  appears at two positions. The value is the same either way; if the position is wanted,
  the table must store positions and break ties in one fixed direction.

## In practice

Sparse tables answer range-minimum and range-maximum queries over static data: the longest
common prefix of two suffixes from a suffix array and its LCP array, lowest common ancestors
after an Euler tour of a tree, and the minimum over a window of a fixed time series. Any
operation for which combining a value with itself changes nothing works the same way:
greatest common divisor, bitwise AND and OR.

Nothing in the standard libraries of the eight languages here provides one; it is a dozen lines
when needed. When the build cost or memory matters, a block decomposition with a sparse
table over block minimums brings the build down to `O(n)` while keeping `O(1)` queries.
