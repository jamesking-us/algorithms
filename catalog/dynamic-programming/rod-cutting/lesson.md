## The idea

A rod of length `n` can be sold whole or cut into pieces of whole-number lengths. Every
length has a price. Which cuts earn the most?

There are `n − 1` places to cut and each is either used or not, so a rod can be cut up in
2ⁿ⁻¹ ways. Instead, work out the best earnings for every shorter rod first.

There are three rows of bars, and in all of them the position is a length.

- `price`, at the top, is the input: `price[k]` is what a piece of length `k` sells for.
- `dp`, in the middle, is the table: `dp[k]` is the most a rod of length `k` can earn.
- `cut`, at the bottom, records the first piece to cut off to earn that much.

To fill in `dp` for one length, shown by the pointer, try every possible **first piece**,
from length 1 up to the whole rod. Selling that piece earns its price. What remains is a
shorter rod, and the most it can earn is already in the table. Each attempt reads one bar of
`price` and one bar of `dp`. The best total goes into `dp`, and the piece that achieved it
into `cut`.

At the end, read `cut` for the full length, cut that piece off, and look up `cut` again for
what remains. The entries used turn orange; their values are the pieces.

## Why it works

The recurrence is

`dp[0] = 0`, and `dp[L] = max(price[p] + dp[L − p])` over every first piece `1 ≤ p ≤ L`.

Any way of cutting a rod of length `L` has a first piece, of some length `p`. It may be the
whole rod: then `p = L` and nothing remains. The pieces are sold separately, so the
remainder of length `L − p` must itself be cut in the best possible way; a better cutting of
the remainder would raise the total. Trying every `p` covers every way of cutting.

## Cost

Length `L` tries `L` first pieces, so the total is 1 + 2 + … + n = n(n + 1)/2 attempts:
**O(n²)** time and **O(n)** space. The same recursion without a table makes 2ⁿ calls.

## Pitfalls

- **Greedy by price per unit fails.** With the textbook prices, among pieces of length 4 or
  less the best price per unit belongs to length 3. Yet a rod of length 4 earns 10 as 2 + 2
  and only 9 as 3 + 1. Choose **The textbook prices, length 4**.
- **Forgetting the uncut rod.** The first piece may be the whole rod. A loop that stops one
  short never considers selling the rod as it is. Choose the **No cut is best** input.
- **Ties.** Different cuttings can earn the same. This version keeps the smallest first
  piece among equals.
- **Cuts that cost money.** If each cut has a price, subtract it whenever the first piece is
  shorter than the rod.

## In practice

Rod cutting is the unbounded knapsack problem in other clothes: lengths are weights, prices
are values, and every length may be used as often as it fits.

The industrial version is the cutting-stock problem: steel, paper, timber and glass are made
in standard sizes and cut to order. It has many orders and many stock pieces and is solved
by integer programming, with a small table of this kind computed again and again inside the
solver to propose new cutting patterns.
