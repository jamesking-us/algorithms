## The idea

A straight line is fixed by two points, a parabola by three, and a polynomial of degree below k by
any k of its points. A **Reed-Solomon code** turns that fact into protection against loss. Treat the
k data symbols as the values of one polynomial at x = 0, 1, ..., k - 1. Work out the same
polynomial's values at more points, n in all, and send all n. If some symbols are lost, **any k**
that arrive fix the polynomial again, and the missing ones are read off it.

On screen k = 4 and n = 7: the data 3, 14, 15, 9 are the first four entries of the `sent` row of the
`symbols` table, and the three extra symbols are the polynomial's values at x = 4, 5 and 6.

The arithmetic is done **modulo a prime**, here 17 (the `modulus` variable). Symbols are the
numbers 0 to 16; sums and products wrap round; and dividing by a number means multiplying by its
**inverse**, the number that multiplies with it to give 1. Every non-zero number has one because 17
is prime. This keeps every symbol the same size and every calculation exact.

The polynomial is never written out. Its value at a new x comes straight from the k known points by
**Lagrange's formula**, and the `interpolation` table shows the working: one row per known point
with its `x` and `y`, the `numerator` (the product of x minus every other point's x), the
`denominator` (the product of this point's x minus every other's), the denominator's `inverse`, and
the `term` y * numerator * inverse. The terms add up to the value.

## Why it works

Two different polynomials of degree below k can agree at no more than k - 1 points, because their
difference is a polynomial of degree below k and has at most k - 1 roots. That holds modulo a prime
just as it does for real numbers. So k points leave exactly one candidate.

- **two-erased**: the symbols at x = 1 and x = 2 arrive as gaps, marked **Erased**. Five symbols
  arrived; the decoder draws the polynomial through the first four (x = 0, 3, 4, 5), evaluates it at
  the two gaps and gets back 14 and 15, marked **Recovered**. It then checks the fifth: the
  polynomial's value at x = 6 equals what arrived, **Spare symbol agrees**.
- **no-loss**: nothing is erased, the data is read off directly, and three spare symbols agree.
- **too-many-erased**: only three symbols arrive. Many cubics pass through three points, one for
  every possible value of a fourth, so nothing can be said about the data and the decoder stops.
- **corrupted**: the symbol at x = 2 arrives as 7 in place of 15, with nothing to announce it
  (**Corrupted in transit** marks it for the viewer; the decoder cannot see the mark). The decoder
  interpolates through the first four symbols, one of them wrong, and all three spares come out
  **Spare symbol disagrees**. It knows something is wrong and cannot say what.

The last case marks the limit of this lesson. An **erasure** is a loss at a known place, and n - k
extra symbols repair n - k erasures. An **error** is a wrong value at an unknown place, and
locating it costs as much again: n - k extra symbols correct only (n - k) / 2 errors. Finding the
error positions is done by further algebra (the Berlekamp-Welch or Berlekamp-Massey algorithms),
which is not shown here.

## Cost

Evaluating Lagrange's formula at one point takes O(k²) multiplications as written, and one
inverse per term, each O(log p) steps of the extended Euclidean algorithm. Encoding n - k extra
symbols is O(k² (n - k)) this way. Production coders precompute the inverses, or work with the
polynomial's coefficients and fast transforms, and reach O(n log n). The overhead in symbols is
exactly n - k, and no code that survives n - k erasures can use fewer: Reed-Solomon codes are
optimal in that sense.

## Pitfalls

- **n cannot exceed the size of the field.** The x values must be different modulo the prime, so
  modulo 17 a block has at most 17 symbols.
- **A modulus that is not prime** has numbers with no inverse, and the division fails.
- **Reducing too late.** Products of several factors overflow machine integers unless each step is
  reduced; subtraction must be kept non-negative before reducing.
- **Agreement of the spares is evidence, not proof.** With no spare symbol left, a corrupted symbol
  passes unnoticed, as the caption of a run with exactly n - k erasures says.
- **Erasures and errors are different budgets.** A decoder told where the gaps are does twice as
  well as one that must find them.

## In practice

Irving Reed and Gustave Solomon published the code in 1960. It protects compact discs and DVDs
against scratches, QR codes against dirt, deep-space telemetry against noise, and data spread
across many disks or machines against the loss of some of them (erasure coding in storage systems
and RAID 6).

Real coders do not work modulo a prime. They use the field of 256 elements, GF(2⁸), so that a
symbol is exactly one byte and addition is exclusive-or; a block then has up to 255 symbols. The
prime 17 is a stand-in chosen so that the arithmetic can be followed by eye. The structure of the
code, a polynomial evaluated at more points than it needs, is the real one.

The interpolation is [Lagrange interpolation](../lagrange-interpolation/) with modular arithmetic
in place of real numbers, and the inverses come from the
[extended Euclidean algorithm](../extended-euclid/). For single flipped bits a
[Hamming code](../hamming-code/) is far cheaper.
