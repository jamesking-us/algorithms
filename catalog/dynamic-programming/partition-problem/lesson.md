## The idea

Can a list of positive whole numbers be split into two groups with the same sum? If the total
is odd, clearly not. If it is even, the question becomes: does some group of the numbers add
up to exactly half the total? The rest then make up the other half. That is subset sum with
the target fixed at `total / 2`.

The trace first adds up the **values** (the `total` and `half` variables), then fills the
**reach** table. Row `i` stands for the first `i` values (the row label is the value just
added) and column `s` for a sum. A cell holds 1 if some of those values add up to exactly `s`.
The top row is the empty group: only sum 0 is reachable. For each later row, the `i` pointer
marks the value being considered, and each cell first reads the cell above it (leave the value
out). If that is 0 and the value fits, it also reads the cell `value` columns to the left in the
row above (put the value in).

If the bottom-right cell is 1, the split exists. Walking back up from it names the groups: where
the cell above also holds 1 the value was not needed and goes to the **second group** (marked
as processed); otherwise it was needed, goes to the **first group** (marked as the answer), and
the walk moves left by the value. In **1, 5, 11, 5** the walk finds `11` on one side and
`5, 5, 1` on the other.

## Why it works

Let `reach[i][s]` mean "some of the first `i` values add up to `s`". A group drawn from the
first `i` values either leaves out value `i`, and then it is a group of the first `i − 1`
adding up to `s`, or includes it, and then the rest add up to `s − value`. So

`reach[i][s] = reach[i − 1][s] or reach[i − 1][s − value]` (the second only when `value ≤ s`),

with `reach[0][0] = 1` and `reach[0][s] = 0` otherwise. The walk back retraces one way the
corner was reached, so the values it picks really do add up to half.

## Cost

The table has `(n + 1) × (S / 2 + 1)` cells for `n` values with total `S`, each filled in
constant time: **O(n · S)** time and space. A single row, updated from right to left, is enough
if the groups themselves are not needed.

This is pseudo-polynomial: fast when the numbers are small, slow when they are large, because
the table grows with their size rather than their count. The general partition problem is
NP-complete, and no algorithm polynomial in the number of digits is known.

## Pitfalls

- **Forgetting the odd total.** It is the cheapest test there is, and without it `total / 2`
  rounds down and the table answers a different question.
- **An even total is not enough.** **Even total, but no split** has total 16, but 9 is larger
  than 8 and the other three values only reach 7: the bottom-right cell stays 0.
- **Reading the walk backwards.** The walk visits rows from the bottom up, so the groups come
  out in reverse order of the input. That does not matter for the sums.
- **Negative numbers** break the table, whose columns start at 0. Shift the values or use a
  different method.

## In practice

Partition is one of Karp's original NP-complete problems, and it is the core of load balancing
between two machines, splitting a bill or a set of tasks fairly, and the "number partitioning"
benchmarks for heuristics. For large inputs the greedy method (give each value, largest first,
to the smaller pile) and the Karmarkar–Karp differencing method get very close to an even split.
Multi-way partition, into `k` equal groups, is much harder and is usually solved by
backtracking with pruning.
