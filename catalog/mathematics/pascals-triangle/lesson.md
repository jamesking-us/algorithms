## The idea

Row `n` of Pascal's triangle lists the binomial coefficients `C(n, 0), C(n, 1), …, C(n, n)`:
the number of ways to choose `k` things out of `n`. Instead of computing each one from
factorials, build the rows in order. Every row starts and ends with 1, and every entry in
between is the sum of the two entries above it:

`C(n, k) = C(n − 1, k − 1) + C(n − 1, k)`.

The table `triangle` has a row for each `n` and a column for each `k`. It fills from the top
down. For every inner cell you see two reads in the row above, the cell above and to the
left and the cell straight above, and then a write. The blank cells above the diagonal are
the entries with `k > n`, which are zero.

After the triangle is built, each input shows off one of its patterns:

- **Eight rows: each sums to a power of two** adds each row into the table `row sums`:
  1, 2, 4, …, 128.
- **The hockey stick: a column adds up to the entry below it** walks down column 2 from
  row 2 to row 6, marking the cells, and keeps a running `total`. It reaches 35, the
  marked cell one row down and one column right: `C(7, 3)`.
- **Shallow diagonals add up to Fibonacci numbers** lights up the cells with `n + k = d`
  for each `d` in turn, going up and to the right, and writes their sum into
  `diagonal sums`: 1, 1, 2, 3, 5, 8, 13, 21, 34, 55.
- **Sixteen rows, odd entries marked: Sierpiński's triangle** marks every odd entry. The
  marked cells form a triangle with three half-size copies of itself, each made of three
  smaller copies, and so on.

## Why it works

To choose `k` of `n` items, look at the last item. Either it is left out, and all `k` come
from the other `n − 1` (`C(n − 1, k)` ways), or it is taken, and `k − 1` more come from the
other `n − 1` (`C(n − 1, k − 1)` ways). The two cases never overlap and cover everything,
so the counts add. With `C(n, 0) = C(n, n) = 1` that recurrence determines the whole
triangle, so the table holds exactly the binomial coefficients.

The patterns follow from the same rule:

- **Row sums.** Each entry of row `n − 1` is added into two entries of row `n`, so row `n`
  sums to twice row `n − 1`. Row 0 sums to 1, so row `n` sums to `2ⁿ`: the number of
  subsets of `n` things, counted by size.
- **Hockey stick.** Replace the entry at the bottom right, `C(7, 3)`, by the two above it,
  `C(6, 2) + C(6, 3)`. Do the same to `C(6, 3)`, and keep going up. Each step peels off one
  entry of column 2, and the process ends at `C(2, 2)`, which is also `C(3, 3)`.
- **Shallow diagonals.** The cells on diagonal `d` are each the sum of a cell on diagonal
  `d − 1` and a cell on diagonal `d − 2`, and every cell on those two diagonals is used
  exactly once. So the diagonal sums obey the Fibonacci rule.
- **Odd entries.** Modulo 2 the rule is `a + b`, which is 1 exactly when one of the two cells
  above is 1. Rows `2ᵏ` to `2ᵏ⁺¹ − 1` are then two copies of rows 0 to `2ᵏ − 1`, side by
  side with a gap of even entries between them. That self-copying is Sierpiński's triangle.
  It has `3ᵏ` odd entries in its first `2ᵏ` rows: 81 in sixteen rows.

## Cost

Building `n` rows writes `n(n + 1)/2` cells and does one addition for each inner cell. That is
`O(n²)` time and space, and every operation is an addition of two numbers that already fit
in a machine word.

| Input | Rows | Cells written | Additions |
|---|---|---|---|
| **Eight rows: each sums to a power of two** | 8 | 36 | 21 |
| **Shallow diagonals add up to Fibonacci numbers** | 10 | 55 | 36 |
| **Sixteen rows, odd entries marked: Sierpiński's triangle** | 16 | 136 | 105 |

If only one row is needed, keep a single array and update it from right to left: each entry
becomes itself plus its left neighbour. That is `O(n)` space. To get a single coefficient,
`C(n, k)` can also be computed with `k` multiplications and divisions, keeping every
intermediate value a whole number.

## Pitfalls

- **Overflow.** Entries grow quickly: the middle of row 34 is above 2³¹. The table here
  stops at 32 rows. The largest entry of row 33, `C(33, 16) = 1166803110`, would still fit;
  `C(34, 17) = 2333606220` would not.
- **Factorials are worse.** `n! / (k! (n − k)!)` overflows long before the answer does:
  `13!` is already above 2³¹ while every `C(13, k)` is below 2000.
- **Off by one at the edges.** The rule needs both cells above. At `k = 0` and `k = n` one of
  them is outside the row; set those entries to 1 rather than reading past the end.
- **In place from left to right is wrong.** Updating a one-row array from the left
  overwrites an entry before the next one has used it.

## In practice

Pascal's triangle is the standard way to precompute a table of binomial coefficients, often
modulo a prime, for combinatorics, probability and dynamic programming. The odd-entry
pattern is Lucas's theorem for the prime 2: `C(n, k)` is odd exactly when every bit set in
`k` is also set in `n`. The same addition rule, with the two cells above weighted by
probabilities, gives the binomial distribution, and the rows of the triangle are the
coefficients of `(x + y)ⁿ`.
