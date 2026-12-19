## The idea

A machine word holds numbers up to about 2⁶⁴. Beyond that, store a number as an array of
digits and do arithmetic the way it is taught in school: one digit at a time, from the
units up, carrying into the next place. Here the digits are decimal, one per cell of the
table `digits`, with the units on the right; the column headed `k` is worth 10ᵏ.

**Addition.** The rows are `carry`, `x`, `y` and `x + y`. For each place from the right,
read the digit of `x` and the digit of `y` (where the number is long enough), add the carry
from the place before, write the last digit of the total into the bottom row, and write the
carry, 0 or 1, into the `carry` row above the next place, exactly as on paper. A carry left
over at the end becomes a new leading digit.

**Multiplication.** The rows are `x`, `y` and `x × y`, and the product row starts blank (as
zeros). Each digit of `y`, from the right, is highlighted in turn. It is multiplied by every
digit of `x`, and each product is added into the product row at the place `i + j`, where `i`
and `j` are the places of the two digits. The digit written is the last digit of
`current + digit × multiplier + carry`, and the rest is the `carry`, shown beside the table,
which moves on to the next place. When a row is done, the last carry goes into the place
just above it.

**999999999999 + 1: one carry runs the whole length** shows the worst case for addition:
every place gives 10, writes 0 and carries 1, and the final carry becomes the leading 1 of
1000000000000.

## Why it works

A number in base 10 is `Σ dₖ·10ᵏ`. For addition, adding the place values and pushing every
ten in place `k` up to a one in place `k + 1` leaves the total unchanged. The total at any
place is at most `9 + 9 + 1 = 19`, so the carry is never more than 1.

For multiplication,
`x · y = (Σ xᵢ·10ⁱ)(Σ yⱼ·10ʲ) = Σ xᵢ·yⱼ·10^(i+j)`,
so every pair of digits contributes its product to place `i + j`. The inner loop keeps the
product row a correct base-10 number after each step: the value
`current + digit × multiplier + carry` is at most `9 + 81 + 9 = 99`, which is again a
digit and a carry below 10. Before row `j` starts, place `j + m` (with `m` the length of `x`)
has never been written, so the last carry can be stored there without an addition.

A product of an `m`-digit and an `n`-digit number has at most `m + n` digits, because
`x < 10ᵐ` and `y < 10ⁿ`. That is the width of the table; the leading place may stay 0, as in
**12345 × 6789 by long multiplication**, whose product 83810205 has eight digits, not nine.

## Cost

Adding two numbers of `n` and `m` digits takes `max(n, m)` digit steps: `O(n)`. Long
multiplication takes one step for every pair of digits: `O(n·m)`, or `O(n²)` for two
`n`-digit numbers.

| Input | Digits | Digit steps |
|---|---|---|
| **Add two 14-digit numbers** | 14 + 14 | 14 |
| **999999999999 + 1: one carry runs the whole length** | 12 + 1 | 12 |
| **12345 × 6789 by long multiplication** | 5 × 4 | 20 |
| **2^32 × 2^32 = 2^64: too big for any 64-bit integer** | 10 × 10 | 100 |

The last input, 4294967296 × 4294967296 = 18446744073709551616, is one more than the
largest unsigned 64-bit integer. Its 20 digits need 100 digit multiplications; doubling the
length of both factors would make it 400.

## Pitfalls

- **Digit order.** Arrays are easiest to work with when index 0 is the units digit, the
  reverse of how numbers are written. Mixing the two orders is the most common bug. The
  code here keeps place `k` in column `width − 1 − k` and converts in one place.
- **Forgetting the final carry.** Without the last step, 999999999999 + 1 would come out as
  000000000000.
- **Leading zeros.** The product table has room for `m + n` digits but may use one fewer.
  Strip leading zeros when the number is read back, and keep at least one digit for zero.
- **Base 10 is for people.** Real libraries use a base that fills most of a machine word,
  2³² or 2⁶⁴, so a 600-digit number has about 30 "digits" instead of 600, and every step
  moves 9 or 19 decimal digits at once. The products then need a double-width register.
- **Signs and subtraction** need their own rules (compare magnitudes, borrow instead of
  carry), which this topic leaves out.

## In practice

Most languages have arbitrary-precision integers built in or in their standard library:
Python's `int`, JavaScript's `BigInt`, Java's `BigInteger`, C#'s `System.Numerics.BigInteger`
and Go's `math/big`. C and C++ use a library such as GMP, and Rust a crate such as
`num-bigint`. They are what make cryptography with 2048-bit numbers possible. For multiplication
they switch algorithms with size: schoolbook for small numbers, Karatsuba (its own topic)
from a few dozen words, Toom-Cook beyond that, and multiplication through the fast Fourier
transform for numbers of many thousands of digits, in time close to `O(n log n)`.
