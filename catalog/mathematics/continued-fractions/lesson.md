## The idea

Any number `x` can be written as

`x = a₀ + 1/(a₁ + 1/(a₂ + 1/(a₃ + …)))`,

written `[a₀; a₁, a₂, a₃, …]`, where `a₀` is a whole number and the other terms are
positive whole numbers. To find the terms, take the whole part `a₀ = ⌊x⌋`, then expand one
over what is left, `1/(x − a₀)`, in the same way, and repeat.

Cutting the expansion after the term `a_k` gives a fraction `p_k/q_k`, the `k`-th
**convergent**. The convergents are the best rational approximations of `x`: no fraction
with a smaller denominator is closer.

Each row of the table `expansion` is one step. The first two columns hold what is being
expanded, then come the term `a`, the convergent `p` and `q`, its value, and its error
`p/q − x`. The chart plots each convergent against a level line at `x`.

## Why it works

For a fraction, "take the whole part and invert the rest" is Euclid's algorithm.
**415/93: Euclid's algorithm in disguise** divides 415 by 93: quotient 4, remainder 43. One
over the rest is 93/43, which gives 2 and remainder 7; then 43/7 gives 6 and remainder 1; then
7/1 gives 7 and remainder 0. So 415/93 = [4; 2, 6, 7], and the dividend and divisor columns
are exactly the pairs Euclid's algorithm passes through.

The convergents need no nested fractions. Starting from `p₋₂/q₋₂ = 0/1` and
`p₋₁/q₋₁ = 1/0`,

`p_k = a_k · p_(k−1) + p_(k−2)`,  `q_k = a_k · q_(k−1) + q_(k−2)`.

For 415/93 this gives 4/1, 9/2, 58/13 and 415/93. Neighbouring convergents satisfy
`p_k · q_(k−1) − p_(k−1) · q_k = ±1`, with the sign alternating, which is why the error column
alternates in sign and why each convergent is already in lowest terms. The convergents
close in on `x` from alternate sides, and the gap shrinks to below `1/q_k²`.

For a quadratic irrational, a number `(P + √D)/Q`, one over the fractional part is again of
that form, so the whole expansion runs on whole numbers. With `s = ⌊√D⌋`, the term is
`a = ⌊(P + s)/Q⌋`, and the next number has `P' = a · Q − P` and `Q' = (D − P'²)/Q`. Only the
value and error columns use the floating-point `√D`.

## Cost

A fraction `n/d` has as many terms as Euclid's algorithm has divisions: at most about
`4.8 · log₁₀ d + 2` (Lamé's theorem), and about `1.9 · log₁₀ d` on average. Each term costs a division and four multiplications. An irrational number has
infinitely many terms; here the expansion stops after a given count.

**3.14159: 22/7 and 355/113** expands 314159/100000 into [3; 7, 15, 1, 25, 1, 7, 4]. The
convergents 3, 22/7, 333/106 and 355/113 have errors −0.14, +0.0013, −0.00008 and
+0.0000029. A large next term (25) means the convergent before it is unusually good:
355/113 is within three millionths of x with a denominator of only 113.

## Pitfalls

- **Expanding a decimal approximation.** Computing the terms of `π` from a floating-point
  value gives correct terms only as far as the precision allows; after that they are noise.
  The whole-number recurrence for `(P + √D)/Q` avoids this.
- **Overflow.** `p_k` and `q_k` grow exponentially, at least as fast as the Fibonacci numbers.
  Use 64-bit or big integers.
- **Negative numbers.** `a₀ = ⌊x⌋` must round down, so `−2.5` is `[−3; 2]`. Integer
  division that rounds towards zero gives the wrong term.
- **The last term.** A finite expansion can end in `a` or in `(a − 1), 1`: `[4; 2, 6, 7]` and
  `[4; 2, 6, 6, 1]` are the same number. The algorithm always produces the first form.

## In practice

**The golden ratio (1 + √5)/2: all ones** is `[1; 1, 1, 1, …]`. Its convergents are
ratios of Fibonacci numbers, 1, 2, 3/2, 5/3, 8/5, …, and with every term as small as
possible it is the number worst approximated by fractions: after 12 terms the error is
still 0.00002. **√19: a repeating pattern** is `[4; 2, 1, 3, 1, 2, 8, 2, 1, 3, …]`: the
square root of a whole number repeats with period ending in `2 · a₀`. The convergent just
before the end of the first period solves Pell's equation: `170² − 19 · 39² = 1`.

Continued fractions choose gear ratios and calendar cycles (a year of 365.2422 days gives
the leap-year rules), find the rational with the smallest denominator in an interval
(Python's `Fraction.limit_denominator`), recover the period in Shor's quantum factoring
algorithm, and break RSA when the private exponent is small (Wiener's attack).
