## The idea

A partition of `n` writes it as a sum of positive integers, where order does not matter:
3 + 2 + 1 and 1 + 3 + 2 are the same partition of 6. Writing the parts from largest to
smallest gives each partition one standard form. The task has two halves: count the
partitions, and list them.

**Counting** uses a table. Let `p(m, k)` be the number of partitions of `m` whose parts are
all at most `k`. A partition counted there either has no part equal to `k`, which leaves
`p(m, k − 1)` of them, or has at least one `k`. Removing one `k` leaves a partition of
`m − k` with parts at most `k`, and those parts can be no bigger than `m − k` either. So
`p(m, k) = p(m, k − 1) + p(m − k, min(k, m − k))`, with `p(0, 0) = 1` for the empty sum and
`p(m, 0) = 0` for `m > 0`. The **counts** table fills row by row; each cell reads the cell to
its left and one cell in the row for `m − k`, higher up. The bottom-right
cell, `p(n, n)`, is the answer, highlighted when the table is done.

**Listing** is a recursion that picks the next part. `partitions(rest, largest)` tries each
part from `largest` down to 1, pushes it on the **parts** stack, and recurses on what is left,
with the next part no larger than this one. When `rest` reaches 0, the stack holds one
partition and `latest` shows it. Each call first reads its own cell of the table: `p(rest,
largest)` is exactly the number of partitions that call is about to list.

## Why it works

The table: the two cases, "no part equals `k`" and "some part equals `k`", do not overlap and
cover every partition with parts at most `k`. Each refers only to cells in earlier rows, or
earlier in the same row, so they are filled before they are read.

The listing: forcing the parts to be non-increasing gives every partition exactly one way to
be built, so none appears twice. Every non-increasing sequence of parts summing to `n` is
some first part followed by a non-increasing sequence for the rest, so none is missed. Trying
the larger part first puts the partitions in reverse lexicographic order: for 6, it starts
6, 5 + 1, 4 + 2, 4 + 1 + 1, 3 + 3 and ends with six 1s.

There are no dead ends. Every call has `largest ≥ 1` whenever `rest > 0`, so every branch
reaches at least one partition. **Partitions of 6** lists 11 partitions in 30 calls,
**Partitions of 8** lists 22 in 67.

## Cost

The table has about `n²/2` cells, each filled with one addition: `O(n²)` time. Keeping only
one row per value of `k`, the usual coin-change loop, brings the space down to `O(n)`.

Listing costs time in proportion to the output, and the output grows fast. `p(n)` is 5 for
**Partitions of 4**, 42 for 10 and 190,569,292 for 100. Hardy and Ramanujan showed it grows
like `e^(π√(2n/3)) / (4n√3)`: faster than any polynomial, slower than `2ⁿ`. Counting stays
cheap long after listing is out of reach.

## Pitfalls

- **Counting compositions instead.** Without the rule that parts never increase, 1 + 2 and
  2 + 1 are both produced, and the count becomes `2ⁿ⁻¹`, the number of ordered sums.
- **The empty partition.** `p(0, 0) = 1` looks odd but is what makes the recurrence work: a
  partition consisting of `m` alone is "one part `m`, then the empty partition of 0".
- **Reading outside the filled triangle.** `p(m − k, k)` with `k > m − k` is not in the table
  here; clamp it to `min(k, m − k)`, which counts the same partitions.
- **Overflow.** `p(n)` passes 2³¹ at `n = 122` and 2⁶³ at `n = 406`.

## In practice

The counting table is the coin-change count with coins 1, 2, ..., `n`, and the same loop
counts ways to make change, ways to fill a knapsack exactly, and similar problems. Listing
partitions appears in combinatorics and in testing, for example to try every way of splitting
a workload into groups. Partitions also index the conjugacy classes of the symmetric group
and the irreducible representations of `Sₙ`, which is where much of their mathematics comes
from. For large `n`, `p(n)` is computed with Euler's pentagonal number recurrence in
`O(n√n)`, or with the Hardy–Ramanujan–Rademacher formula.
