## The idea

Many sequences move forward by a fixed linear rule. For the Fibonacci numbers the rule
takes the pair `(F(k + 1), F(k))` to `(F(k + 2), F(k + 1))`, and that is multiplication by the
matrix

```
Q = | 1  1 |
    | 1  0 |
```

So `n` steps forward is multiplication by `Qⁿ`, and `Qⁿ` holds the answer directly:

```
Qⁿ = | F(n + 1)  F(n)     |
     | F(n)      F(n − 1) |
```

`Qⁿ` can be computed with about `2 log₂ n` matrix multiplications instead of `n`, by the same
trick as fast exponentiation of numbers. Write `n` in binary; the table `bits of n` shows it,
the column headed `k` worth `2ᵏ`. The table `power` holds `Q`, then `Q²`, `Q⁴`, `Q⁸`, …, each
the square of the one before. Reading the bits from the right, every bit that is 1 turns
orange and multiplies `power` into `result`, which starts as the identity matrix. At the end
`result` is `Qⁿ`, and its top-right cell is `F(n)`.

Every multiplication is visible: four reads in each of the two matrices for each output
cell (row `i` of the left one, column `j` of the right one), then four writes. All four new
entries are worked out before any is written, so a matrix can be multiplied by itself in
place.

In **F(10): n = 1010 in binary** the bits are 1, 0, 1, 0 from the left. Reading from the
right: bit 0 is 0, square to `Q²`; bit 1 is 1, so `result = Q²`, square to `Q⁴`; bit 2 is 0,
square to `Q⁸`; bit 3 is 1, so `result = Q² · Q⁸ = Q¹⁰`. Its top-right entry is 55.

## Why it works

`Qᵃ · Qᵇ = Qᵃ⁺ᵇ`, and `n` is the sum of the powers of two where its bits are 1. So the product
of those `Q^(2ᵏ)` is `Qⁿ`. Squaring `Q^(2ᵏ)` gives `Q^(2ᵏ⁺¹)`, so one squaring per bit
produces all the powers needed. After processing bit `k`, `result` holds `Q` raised to the
part of `n` made of bits 0 to `k`.

The matrix identity itself is proved by induction: it holds for `n = 1`, and multiplying
`Qⁿ` by `Q` adds the two columns into the first column and moves the old first column into
the second, which is exactly the Fibonacci step applied to each row.

Matrix multiplication is associative, which is all the method needs. It is not commutative
in general, but every factor here is a power of the same `Q`, so the order does not matter.

## Cost

A number with `b` bits takes `b − 1` squarings and one multiplication per 1-bit. A 2 × 2
multiplication is 8 scalar multiplications and 4 additions, so `F(n)` costs `O(log n)`
arithmetic operations. Iterating the recurrence costs `n` additions.

| Input | n in binary | Squarings | Multiplications into `result` |
|---|---|---|---|
| **F(10): n = 1010 in binary** | 1010 | 3 | 2 |
| **F(32): squarings only, one multiplication** | 100000 | 5 | 1 |
| **F(45): the matrix then holds F(46), the largest Fibonacci number below 2^31** | 101101 | 5 | 4 |
| **F(1000) modulo 1000: the last three digits** | 1111101000 | 9 | 6 |

For `n = 1000` that is 15 matrix multiplications, 120 scalar multiplications, against 999
additions for the loop. The gap grows quickly: `n = 10¹⁸` needs about 60 squarings.

Without a modulus, the numbers grow too: `F(n)` has about `0.21 n` decimal digits, so for
large `n` the cost is dominated by multiplying big integers, not by counting operations.

## Pitfalls

- **Overflow.** Without a modulus, `F(47)` is above 2³¹. **F(45): the matrix then holds
  F(46), the largest Fibonacci number below 2^31** is the limit for 32-bit cells: `Q⁴⁵` has
  `F(46) = 1836311903` in its top-left corner. With a modulus `m` below 2³¹, every entry is
  below `m` and every product below 2⁶², so 64-bit arithmetic is enough; the code reduces
  after each product sum.
- **Multiplying in place.** Writing `result[0][0]` before computing `result[0][1]` would use
  the new value. Compute all four entries first.
- **One squaring too many.** After the most significant bit, a further square is never used,
  and without a modulus it could overflow. The loop skips it.
- **Bigger matrices cost more.** A recurrence of order `d` needs a `d × d` matrix, and each
  multiplication costs `d³`. For large `d` with a single `n`, other methods (polynomial
  arithmetic modulo the characteristic polynomial) are cheaper.

## In practice

The same method computes the `n`th term of any linear recurrence with constant
coefficients, counts paths of length `n` in a graph (the `n`th power of its adjacency
matrix), and advances linear random number generators by many steps at once, which is how
parallel streams of a generator are given starting points far apart. In **F(1000) modulo
1000: the last three digits** the answer is 875: computing it never needs the 209 digits of
`F(1000)`. For Fibonacci numbers specifically, libraries use the "fast doubling" identities
`F(2k) = F(k)(2F(k + 1) − F(k))` and `F(2k + 1) = F(k)² + F(k + 1)²`, which are this matrix
squaring with the redundant entries removed.
