## The idea

Two simple ways to answer range sums over an array sit at opposite ends. Adding up the values
in the range costs `O(n)` per query and `O(1)` per update. A prefix-sum array costs `O(1)` per
query and `O(n)` per update, because one change moves every later prefix. Square-root
decomposition sits in the middle, at `O(√n)` for both, with nothing more than one extra array.

Cut the array into blocks of `b` values and keep the sum of each block. The row `values` is the
array and the row `blocks` holds one sum per block; `block size` in the panel is `b`, the
smallest number whose square is at least `n`. During the build, the bracket `block` walks
across `values` one block at a time while that block's sum is written.

- **range_sum(lo, hi).** The bracket `query` covers the range. Its first and last blocks are
  usually only partly inside it, so their values are added one by one (those blocks are marked
  as active, and `block` covers the part that is read). Every block strictly between them lies
  wholly inside the range, so its stored sum is used as it is (marked as on the path). The
  answer is `sum`.
- **update(i, v).** Write the value, and change its block's sum by the difference `v - old`.

**Sixteen values in four blocks: three range sums** asks for positions 2 to 13: two values from
block 0, the sums of blocks 1 and 2, and two values from block 3. That is six reads instead of
twelve.

## Why it works

The blocks partition the array, so any range is a stretch of one block's tail, then whole
blocks, then a stretch of one block's head. The middle part is exactly the union of whole
blocks, and the sum over a union of disjoint pieces is the sum of their sums. The only thing
the block sums promise is that each equals the sum of its block's values, and an update keeps
that true by adding the change to the one block that contains the position.

If both ends fall in the same block there are no whole blocks in between, and the query is
answered from the values alone. The second query of **Sixteen values in four blocks: three
range sums**, positions 5 and 6, does that.

The cost balances because of the choice of `b`. A query reads at most `2(b - 1)` values at the
ends and at most `n / b` block sums in the middle. The sum `2b + n/b` is smallest when `b` is
about `√n`, which makes both terms about `√n`.

## Cost

| Operation | Time |
|---|---|
| Build | O(n) |
| range_sum | O(√n): at most about 2√n values and √n block sums |
| update | O(1) for sums; O(√n) for operations without an inverse, such as minimum |
| Memory | O(√n) besides the array |

**A point update changes one value and one block sum** asks for the same range before and after
changing position 6 from 4 to 9. The update touches two numbers, and the second answer is 5
larger than the first.

The constant factors are small and the memory access is sequential, so for moderate `n` this
can beat a segment tree in practice, even though `O(√n)` grows faster than `O(log n)`.

## Pitfalls

- **The last block.** When `n` is not a multiple of `b`, the last block is shorter. **Ten
  values: the last block is shorter** has blocks of 4, 4 and 2; computing a block's end as
  `(k + 1) b - 1` without capping it at `n - 1` reads past the array.
- **Both ends in one block.** The general case adds "the tail of the first block" and "the head
  of the last block"; if they are the same block, the values are counted twice.
- **Updates on non-invertible operations.** A sum can be patched with the difference. A minimum
  cannot: if the old minimum of a block is overwritten, the block has to be scanned again.
- **Ends that are whole blocks.** This implementation always reads the end blocks value by
  value, even when the range covers them fully, as `range_sum(0, 15)` shows. Using the stored
  sum in that case is a small saving that does not change the bound.

## In practice

The same idea, blocks of about `√n` with a summary per block, appears far beyond sums: range
minimum, counting values below a threshold (keep each block sorted), and lazy range updates
(keep a pending addition per block). Mo's algorithm orders offline range queries by block so
that a sliding window moves only `O(n√n)` steps in total. Databases use the same shape when
they keep per-page or per-zone summaries ("zone maps") and skip whole pages whose minimum and
maximum show that no row can match.

When `O(log n)` per operation matters, use a Fenwick tree or a segment tree instead; both
appear in this module. Square-root decomposition is the one to reach for when the per-block
summary is awkward to combine in a tree, or when the code has to be short and obviously right.
