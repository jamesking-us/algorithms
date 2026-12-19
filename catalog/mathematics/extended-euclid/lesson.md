## The idea

Euclid's algorithm finds `g`, the greatest common divisor of `a` and `b`. The extended
algorithm also finds two whole numbers `x` and `y` with `a × x + b × y = g`. It does so by
keeping, for every remainder, a recipe that makes it out of `a` and `b`.

The table has one row for each remainder. Column `r` is Euclid's algorithm unchanged: each
entry is the remainder of the two above it. Columns `x` and `y` are the recipe, and in
every row `a × x + b × y = r`.

The first two rows need no work: `a` is 1 of `a` and 0 of `b`, and `b` is 0 of `a` and 1 of
`b`. For each later row, `q` is the quotient of the two remainders above, and the new row
is the row two above minus `q` times the row above. The same subtraction is done in all
three columns.

When `r` reaches 0, three cells of the row before it turn orange: the gcd and the two
coefficients. In **240 and 46** they read 2, −9 and 47, and the caption confirms it:
240 × −9 + 46 × 47 = 2.

## Why it works

Suppose two rows both satisfy `a × x + b × y = r`. Subtract `q` times one from the other,
column by column. The result satisfies the equation too, because both sides were treated
alike. And in column `r` that subtraction is exactly how a remainder is computed:
`r₀ − q × r₁`. So every row satisfies the equation, the last non-zero remainder included,
and that remainder is the gcd.

The last row is not wasted. Its remainder is 0, so it gives a way to make nothing:
240 × 23 + 46 × −120 = 0. Up to sign those coefficients are `b / g` and `a / g`.

The main use is the modular inverse. The inverse of `a` modulo `m` is the number that gives
remainder 1 when multiplied by `a`. If the gcd of `m` and `a` is 1, the table gives
`m × x + a × y = 1`. The first term is a multiple of `m`, so `a × y` leaves remainder 1,
and `y` is the inverse.

**A modular inverse: 23 modulo 120** runs the table for 120 and 23 and ends with
120 × −9 + 23 × 47 = 1. The inverse is 47: 23 × 47 is 1081, which is 9 × 120 + 1.

In **No inverse: 21 modulo 77** the gcd is 7. Everything that can be made from 21 and 77 is
a multiple of 7, and 1 is not, so no inverse exists.

## Cost

The same number of divisions as Euclid's algorithm, at most about `2 × log₂(min(a, b))`,
with a constant amount of extra work for each.

The slowest inputs are again consecutive Fibonacci numbers. In
**Consecutive Fibonacci numbers** every quotient is 1, the run takes nine divisions for 89
and 55, and columns `x` and `y` fill with Fibonacci numbers of alternating sign.

The coefficients stay small. No entry of `x` is larger in size than `b`, and no entry of
`y` is larger than `a`, so nothing overflows that the inputs did not.

The table is there to be looked at. Each new row depends only on the two before it, and
the code keeps just those two.

## Pitfalls

- **Negative coefficients.** One of `x` and `y` is almost always negative. An inverse is
  expected in the range 0 to `m − 1`, so it has to be brought back into range. In C, C++,
  C#, Go, Java, Rust and TypeScript the `%` operator keeps the sign of the left operand, so
  `y % m` can be negative. Use `(y % m + m) % m`, `Math.floorMod` in Java or `rem_euclid` in
  Rust.
- **Not checking the gcd.** When the gcd is not 1 the algorithm still returns a `y`. It is
  not an inverse.
- **Unsigned integers.** The coefficients alternate in sign. Unsigned types wrap around
  and give nonsense.
- **Expecting one answer.** If `x, y` is a solution, so is `x + b / g, y − a / g`. The
  algorithm returns a pair of small numbers, and other code may return a different pair.

## In practice

Modular inverses are the everyday use: the private exponent of an RSA key is an inverse
computed this way, and dividing modulo a prime means multiplying by an inverse. Python
exposes it as `pow(a, -1, m)` and Java as `BigInteger.modInverse`.

The same table solves `a × x + b × y = c` in whole numbers, which is possible exactly when
`g` divides `c`, and it combines remainders in the Chinese remainder theorem. When the
modulus is prime there is an alternative: the inverse of `a` is `a` to the power `m − 2`,
by fast exponentiation.
