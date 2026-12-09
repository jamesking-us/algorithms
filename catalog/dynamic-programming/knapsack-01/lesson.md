## The idea

Each item has a weight and a value. The knapsack holds a limited total weight. Choose the
items to pack so that their total value is as large as possible. An item is either taken
whole or left behind, never split and never taken twice: that is the "0/1".

Trying every set of items takes 2ⁿ attempts. Packing by value per unit of weight is fast but
wrong. Choose the **Best value per weight is the wrong first pick** input: the `w1 v6` item
has the best ratio, but once it is in, the other two no longer fit together, and together
they are worth 22.

The table has one row per item, labelled with its weight and value, under a row labelled
`none`. There is one column per capacity, from 0 up to the full capacity. The cell in a row
and in column `c` answers a smaller question: using only the items in this row and the rows
above it, what is the most value that fits in capacity `c`?

Each cell is filled from at most two cells of the row above:

- **Leave the item.** The value is the cell directly above.
- **Take the item**, if it fits. The value is the item's own, plus the cell in the row above
  that lies `weight` columns to the left: the best use of the room that remains.

The cell gets the larger of the two. The bottom-right cell is the answer.

## Why it works

Writing `w` and `v` for the weight and value of the item in row `i`:

`dp[i][c] = dp[i−1][c]` if `w > c`, otherwise `max(dp[i−1][c], dp[i−1][c − w] + v)`.

The best set for the first `i` items and capacity `c` either contains item `i` or does not.
If it does not, it is a best set for the first `i − 1` items and the same capacity. If it
does, the rest of the set is a best choice from the first `i − 1` items for capacity `c − w`;
if it were not, a better rest would make a better whole. Those are exactly the two cells
read.

Reading from the row *above* is what keeps each item to a single use: that row knows nothing
about item `i`.

To recover the items, walk back from the bottom-right cell. Where a cell equals the one
above it, the item in that row was not needed: step up (blue). Where it differs, the item
was taken (orange): step up, and left by the item's weight. The orange rows are what to
pack.

## Cost

With `n` items and capacity `W` there are (n + 1)(W + 1) cells and each takes constant work:
**O(nW)** time and space.

That is not as good as it looks. `W` is a number, not a size: a capacity with twice as many
digits makes the table enormously wider. The problem is NP-hard, and no algorithm is known
whose time is polynomial in the length of the input.

If only the best value is needed, one row is enough, cutting space to O(W).

## Pitfalls

- **The one-row version must be filled from right to left.** Filled from left to right, a
  cell reads entries that already include the current item, and the item is used again.
  That computes the *unbounded* knapsack instead.
- **Weights must be whole numbers**, because they index columns. Weights with fractions have
  to be scaled up first.
- **Not the fractional knapsack.** If items can be split, taking the best value per weight
  first is optimal and no table is needed.
- **More than one best set.** When taking and leaving an item give the same value, either is
  right. This walk back leaves the item.

## In practice

The same shape appears whenever a budget is spent on indivisible things: choosing projects
within a budget, loading cargo, picking files to fill a disk. Small capacities are solved
with this table. Large instances use branch and bound or an integer programming solver, and
there are approximation schemes that round the values and then run a table like this one to
get within any chosen percentage of the best.
