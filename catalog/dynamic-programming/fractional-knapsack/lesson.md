## The idea

A knapsack carries a limited weight. Each item has a weight and a value, and the aim is to
pack the most value. In this version the items can be cut: think of flour, fuel or gold
dust. Taking a part of an item takes the same part of its value.

A greedy rule solves it. Work out the value of each item per unit of weight. Take the
richest item first, as much of it as fits, then the next richest, until the knapsack is
full. At most one item is cut: the last one taken.

The table lists the items from the richest per unit of weight to the poorest. Their names,
A, B, C and so on, show the order in which they were given. Column `w` is the weight, `v`
the value and `take` the weight that goes into the knapsack. `room` is the capacity still
free, and `total value` is the value packed so far. The pass goes down the table and takes
as much of each item as there is room for. A `take` cell turns orange when something is
taken and grey when the knapsack is already full.

In **Three items, room for two and part of the third** the items are worth 6, 5 and 4 per
unit. A and B go in whole, which uses 30 of the 50. Then 20 of C's 30 fit, worth two
thirds of 120. The total is 60 + 100 + 80 = 240.

## Why it works

Think of every item as a pile of small equal pieces, each worth the item's value per unit.
A full knapsack holds a fixed number of pieces, and only their worth matters. Suppose a
packing leaves out a piece of a richer item and contains a piece of a poorer one. Swapping
the two keeps the weight and raises the value. So no packing can beat the one that holds
the richest pieces, and that is the one the greedy rule builds.

The argument depends on cutting. With items that must be taken whole it fails. Take the
same three items and the same capacity of 50. Greedy packs A and B for 160 and leaves room
for 20 that nothing fits. The best whole packing is B and C, worth 220. The unused room is
what defeats the greedy rule, and cutting removes it.

**The best item does not fit whole** shows how much cutting matters. The richest item
weighs 8 and the capacity is 5. Five eighths of it, worth 25, fills the knapsack, and that
is better than anything made from the other two.

**Six items, out of order** shows the sort. The items arrive in the order A to F and are
packed in the order F, C, A. F and C go in whole, 10 of A's 12 fill the rest, and D, B and
E are never touched.

In **Room for everything** the capacity is larger than all the weights together. Every
item is taken whole, 6 units of room are left, and the order made no difference.

## Cost

The sort takes `O(n log n)`. The pass takes `O(n)`.

## Pitfalls

- **Comparing ratios as floating-point numbers.** Two ratios that are equal, or nearly
  equal, can come out in the wrong order after rounding. This code compares `v₁ / w₁` with
  `v₂ / w₂` by testing `v₁ × w₂ > v₂ × w₁`, which is exact in integers. The products need
  64 bits.
- **Integer division.** The value of a part is `value × take / weight`. With integer
  operands C, C++, C#, Go, Java and Rust round the quotient down. Convert to floating point first, and
  multiply before dividing.
- **Items that cannot be cut.** The greedy rule is wrong for them, as shown above. That is
  the 0/1 knapsack problem, which needs dynamic programming.
- **Zero weights.** An item with no weight has no ratio. This code requires positive
  weights. A weightless item with any value should simply be taken.

## In practice

The problem turns up directly when the goods really are divisible: loading bulk cargo,
spreading a budget over purchases priced per unit, or sharing bandwidth among requests.

Its most frequent use is as a part of a harder problem. The fractional answer is never
less than the best whole-item answer, and it is fast to compute. Branch and bound solvers
for the 0/1 knapsack compute it at every step to decide whether a partial packing can
still beat the best one found. In the example above the bound is 240 and the true answer
is 220.
