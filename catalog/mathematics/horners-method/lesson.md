## The idea

To evaluate a polynomial such as `2x³ − 6x² + 2x − 1` at `x = 3`, the obvious way computes
each power of `x` and each term separately. Horner's method rewrites the polynomial as
nested multiplications:

`2x³ − 6x² + 2x − 1 = ((2 · x − 6) · x + 2) · x − 1`

and works from the inside out. Start with the leading coefficient. Then, for each further
coefficient, multiply the running value by `x` and add the coefficient.

The bars are the coefficients, highest power first, and the pointer `next` shows the one
being added. The table below them is the same calculation laid out as synthetic division,
the shortcut for dividing by `x − c` taught in algebra classes. The top row holds each
running value times `x`, the carried amount; the bottom row holds the running values. The
variables count the multiplications.

## Why it works

Factoring out `x` from every term but the last, again and again, turns
`a₃x³ + a₂x² + a₁x + a₀` into `((a₃x + a₂)x + a₁)x + a₀`. The two expressions are equal by
the distributive law, so the loop computes exactly the polynomial.

**2x³ − 6x² + 2x − 1 at x = 3** gives running values 2, 0, 2 and 5, so `p(3) = 5`. The
running values are useful in themselves: all but the last are the coefficients of the
quotient when `p(x)` is divided by `x − 3`, and the last is the remainder. Here
`p(x) = (x − 3)(2x² + 0x + 2) + 5`. That the remainder equals `p(3)` is the remainder
theorem, and Horner's loop is synthetic division.

**x³ − 6x² + 11x − 6 at a root, x = 2** ends with remainder 0. So `x − 2` divides `p`
exactly, and the other running values, 1, −4, 3, give the quotient `x² − 4x + 3`. Dividing
out a root found by Newton's method or bisection this way, called deflation, leaves a
smaller polynomial for finding the next root.

**The digits 4, 0, 9, 6 at x = 10** shows that reading a number in positional notation is
Horner's method: 4, then 40 + 0, then 400 + 9, then 4090 + 6 = 4096. Any base works the
same way.

## Cost

A polynomial of degree `n` takes exactly `n` multiplications and `n` additions, and no
extra memory beyond the running value. **x⁵ − 3x² + 1 at x = −2** needs 5 multiplications
to reach −43, even though three of its coefficients are zero.

Computing each term separately, with powers built by repeated multiplication, takes
`n + (n − 1) + … + 1 = n(n + 1) / 2` multiplications: 15 for degree 5. Keeping a running
power brings that down to `2n − 1`, still nearly twice Horner's count. For general
polynomials evaluated once, `n` multiplications is known to be the minimum.

## Pitfalls

- **The order of the coefficients.** Horner's loop starts from the highest power. Code that
  stores coefficients lowest power first, as many libraries do, must run the loop
  backwards. Mixing the two conventions evaluates the reversed polynomial without any error
  message.
- **Missing powers.** A zero coefficient still needs its multiplication by `x`. Skipping it
  shifts every lower term by one power.
- **Sparse polynomials.** For `x¹⁰⁰⁰ + 1`, Horner's method does 1000 multiplications, while
  repeated squaring computes `x¹⁰⁰⁰` in about 15. Horner suits dense polynomials.
- **Cancellation.** Near a root the running values can be large with opposite signs, and
  the final small result carries few correct digits. This limits how precisely any method
  can evaluate a polynomial near its roots.

## In practice

Horner's method is how compilers, math libraries and hardware evaluate the polynomials that
approximate `sin`, `exp` and `log`: a short polynomial in Horner form, sometimes split into
two interleaved halves (Estrin's scheme) so that a processor can run the multiplications in
parallel. The `fma` instruction, a fused multiply and add, performs one Horner step in a
single rounding. Hash functions over strings, such as the rolling hash in Rabin-Karp, are
Horner evaluations of the characters at a chosen base, and parsing a decimal number is
what **The digits 4, 0, 9, 6 at x = 10** does, one character at a time.
