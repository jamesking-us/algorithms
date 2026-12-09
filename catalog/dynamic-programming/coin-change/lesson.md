## The idea

Given a set of coin values, each available in any quantity, find the fewest coins that add
up to an amount.

The obvious method is greedy: keep taking the largest coin that still fits. Choose the
**Greedy fails** input to see why that is not enough. With coins 1, 3 and 4, greedy makes 6
as 4 + 1 + 1, three coins, when 3 + 3 does it in two.

Instead, solve every amount from 0 upwards. There are three rows of bars.

- `coins`, at the top, is the input.
- `dp`, in the middle, holds for each amount the fewest coins that make it.
- `used`, at the bottom, records which coin was added last to reach that count.

To fill in `dp[a]`, try each coin in turn as the **last** coin of the answer. If the coin is
worth `c`, the rest of the answer has to make `a − c`, and the best way to do that is already
in the table. One more than the smallest of those entries is the answer for `a`.

A bar of height `amount + 1` means "cannot be made". Every bar starts that tall and drops
when a real answer is found. An amount that no coin can complete turns grey.

At the end the coins are read off `used`: take the coin recorded for the full amount,
subtract it, and look up what is left. Those entries turn orange.

## Why it works

The recurrence is

`dp[0] = 0`, and `dp[a] = 1 + min(dp[a − c])` over every coin `c ≤ a`.

Any way of making `a` has a last coin, `c`. Take it away and what remains makes `a − c`. If
the whole list is as short as possible, so is the remainder: a shorter remainder would give
a shorter whole. So the best answer for `a` is one coin more than the best answer for some
`a − c`, and trying every coin finds which. Each `a − c` is smaller than `a`, so its entry is
already final.

The marker `amount + 1` needs no special handling. Every coin is worth at least 1, so no
real answer uses more than `amount` coins, and the marker is larger than all of them. Adding
1 to it gives something larger still, so an impossible remainder never wins the minimum.

## Cost

With `n` the amount and `k` the number of coin values, there are `n` entries and each tries
`k` coins: **O(nk)** time and **O(n)** space.

The cost grows with the size of the amount itself, not with the number of digits needed to
write it down. Doubling the amount doubles the work.

## Pitfalls

- **Trusting greedy.** It is correct for some coin systems, such as 1, 5, 10, 25, and wrong
  for others. Without a proof for the system in hand, use the table.
- **A huge "infinity".** Using the largest integer as the marker overflows when 1 is added
  to it. `amount + 1` is large enough and safe.
- **Amounts that cannot be made.** With no coin worth 1, some amounts have no answer. Choose
  **Coins 3, 5 cannot make 7** and watch the grey bars. The result must be checked against
  the marker before it is reported.
- **A different question.** Counting the *number of ways* to make an amount uses a sum
  instead of a minimum, and its loops must be nested the other way round so that the same
  coins in a different order are not counted twice.

## In practice

Real currencies are designed so that greedy works, which is why a till does not need this
table. The recurrence earns its keep where the "coins" are arbitrary: postage from the stamps
on hand, cutting stock into standard lengths, the unbounded knapsack problem.

It is also a shortest-path problem in disguise. Treat each amount as a node and each coin as
an edge of length 1 from `a − c` to `a`; a breadth-first search from 0 finds the same answers.
