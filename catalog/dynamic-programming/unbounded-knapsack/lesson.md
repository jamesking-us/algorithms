## The idea

Each item has a weight and a value, and the knapsack holds a limited total weight. Pack it
for the greatest total value, where, unlike the 0/1 knapsack, every item may be packed as
many times as you like. Think of choosing stock to fill a lorry, not of choosing which of
your own belongings to take.

Because the supply of every item is unlimited, the items already used do not matter, only
the room that is left. So one row is enough. The `weights` and `values` bars at the top
describe the items, numbered from 0. Below them, `best[c]` is the most value that fits in
capacity `c`, filled from 0 upwards (the `capacity` pointer shows which).

To fill `best[c]`, try every item as the **last** one packed. If item `k` fits, packing one
copy of it leaves `c − weight[k]` of room, and the best use of that room is already in
`best`. The candidate is `best[c − weight[k]] + value[k]`, and `best[c]` is the largest
candidate, or 0 when nothing fits.

At the end the walk back finds, at each capacity, an item whose copy accounts for the
difference, marks it and the capacity in orange, and moves left by its weight. An item can
turn orange more than once: in **One item, taken again and again** the only item is packed
three times.

## Why it works

Take a best load for capacity `c` and remove any one copy of an item `k` from it. What remains
fits in `c − weight[k]`, and it must be a best load for that capacity; otherwise a better one
plus item `k` would beat the best for `c`. So

`best[0] = 0`, and `best[c] = max(0, max over items with weight[k] ≤ c of
best[c − weight[k]] + value[k])`.

Every cell read is to the left of `c`, so it is already final. Nothing stops the load for
`c − weight[k]` from containing item `k` already, which is exactly what allows repeats.

In **Best value per weight is the wrong first pick** the weight-5 item has the best value per
weight, 2, but after it only 2 units of room remain and nothing fits: 10. The weight-4 and
weight-3 items together fill all 7 units for 12. In **No load fills the knapsack exactly**
the best load weighs 10 of the 11 units; the leftover unit is reported as `left empty`.

## Cost

With `n` items and capacity `W`, each of the `W` cells tries every item: **O(nW)** time and
**O(W)** space. As with the 0/1 knapsack this is pseudo-polynomial: `W` is a number, not the
size of the input.

## Pitfalls

- **The direction of the loop is the whole difference.** The one-row 0/1 knapsack must sweep
  capacities from high to low, so that each item is used once. Here the sweep goes from low
  to high, so a cell can build on a load that already holds the same item.
- **Greedy by value per weight is not optimal** for whole items, as the input above shows,
  though it is for the fractional knapsack.
- **Not every capacity can be filled exactly.** Starting `best` at 0 for every capacity means
  room may be left over. If the load must fill the knapsack exactly, start the unreachable
  capacities at minus infinity instead.

## In practice

Coin change is the same recurrence with the coins as the weights, every coin worth 1, the
minimum in place of the maximum, and amounts that must be made exactly. Rod cutting is the unbounded knapsack with the piece lengths as weights. Cutting
stock problems in manufacturing, where long rolls of paper or steel are cut into ordered
widths, use this table as a subroutine inside larger optimization methods such as column
generation.
