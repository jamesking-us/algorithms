## The idea

Multiplying two polynomials term by term takes one multiplication for every pair of
coefficients: n² of them. There is a second way to hold a polynomial. One with n
coefficients is fixed by its values at any n points, and in that form multiplying is
cheap: the value of the product at a point is the product of the two values. So evaluate
both polynomials at n points, multiply the values in pairs, and turn the n values of the
product back into coefficients.

That only helps if evaluating is cheap, and at n arbitrary points it costs n² again. The
fast Fourier transform chooses the points so that the work halves at every level. Split a
polynomial P into its even and odd coefficients, E and O:

`P(x) = E(x²) + x·O(x²)` and `P(−x) = E(x²) − x·O(x²)`

If the points come in pairs x and −x, the two halves need to be evaluated only at the
squares, of which there are half as many. For this to repeat, the squares must again come
in pairs, and their squares too. The n-th **roots of 1** do exactly that when n is a power
of two: the complex numbers `wᵏ`, where `w = cos(2π/n) + i·sin(2π/n)` is a turn of 1/n
round the unit circle.

**What is on screen.** Each plane is the complex plane, with the real part across and the
imaginary part up. The points `a0`, `a1`, ... are the entries of the array `a`, and `b`
and `c` likewise. At the start the entries are the coefficients, lowest power first,
padded with zeros to a power of two that has room for the product, so every point lies
on the real axis. One transform works on one array in place:

1. **Reorder.** Every entry moves to the index whose binary digits are its own index
   reversed: with eight entries, 1 (`001`) changes places with 4 (`100`), and 3 with 6.
   This puts the even coefficients in the left half and the odd in the right, and does the
   same inside each half, all the way down.
2. **Combine.** Stage by stage, blocks of 2, then 4, then 8 entries are built from their
   two finished halves. Two entries `u` and `v`, one from each half, are looked at
   together and replaced by `u + w·v` and `u − w·v`. This step is called a butterfly. The
   variable `w` names the root it uses, as a fraction of a full turn: `e^(2πi·1/4)` is a
   quarter turn, which is `i`.

After the last stage, entry k holds the polynomial's value at `wᵏ`. The products of the
values are added to the plane `c`, and `c` is transformed back: the same procedure with
the roots turning the other way, and every butterfly halving its two results, which over
log₂ n stages divides by n. The points of `c` come to rest on the real axis, at the
coefficients of the product. Rounding them gives the array `product`.

In **(1 + 2x + 3x²)(4 + 5x)** the length is 4 and `w` is `i`. The values of `a` at 1, `i`,
−1 and −`i` are 6, −2 + 2i, 2 and −2 − 2i: the first is the sum of the coefficients, the
third is 1 − 2 + 3. Those of `b` are 9, 4 + 5i, −1 and 4 − 5i. Their products, 54,
−18 − 2i, −2 and −18 + 2i, transform back into 4, 13, 22 and 15: the product is
4 + 13x + 22x² + 15x³.

## Why it works

**The butterfly.** Take a block of size s after the reordering and all smaller stages.
Its left half holds the values of E, and its right half the values of O, at the
(s/2)-th roots of 1. Position k of the finished block must hold
`P(rᵏ) = E(r²ᵏ) + rᵏ·O(r²ᵏ)`, where `r` is a turn of 1/s: that is `u + w·v` with `w = rᵏ`.
Position k + s/2 must hold the value at `rᵏ⁺ˢᐟ²`. Half a turn is −1, so that point is
`−rᵏ`, and the value is `u − w·v`. One multiplication serves both.

**The reordering.** The first split sends coefficients with an even index to the left
half, so the lowest binary digit of an index decides the highest digit of its position.
The next split, inside each half, does the same with the second digit. Carried to the
end, each entry lands at its index read backwards.

**The network.** **The butterfly network for n = 8** draws the wiring. Column 0 is the
array after the reordering and each later column the array after one more stage; every
entry of a column is computed from the two entries of the column before that are joined
to it. The wires light up as each butterfly is done. Every output depends on every input,
through exactly one path, and yet each column costs only n/2 multiplications. The input
is 1 + x + x² + x³, and its values come out as 4 at 1 and 0 at −1, `i` and −`i`, the
other fourth roots of 1, where `(x⁴ − 1)/(x − 1)` vanishes.

**The way back.** Transforming with the roots turned the other way and dividing by n
undoes the transform, because for any j that is not a multiple of n, the j-th powers of
the n roots of 1 add up to zero. Halving in every butterfly divides by 2 once per stage,
log₂ n times in all, which is n. It also keeps the points inside the plane: half the sum
of two numbers is never larger in size than the larger of them, and `w` has size 1.

**Rounding.** The cosines and sines are not exact, so the coefficients come back a hair
away from whole numbers, with imaginary parts near 10⁻¹⁵. As long as the error is below a
half, rounding to the nearest whole number gives the exact answer. In the inputs here the
largest error is about 10⁻¹⁴.

## Cost

A transform of length n has log₂ n stages of n/2 butterflies, each with one complex
multiplication. A product needs three transforms and n multiplications of values, so it
costs O(n log n) against n² for the school method.

| Input | Length n | Butterflies in all | Term-by-term multiplications |
|---|---|---|---|
| **(1 + 2x + 3x²)(4 + 5x)** | 4 | 12 | 6 |
| **(1 + x)³ times itself** | 8 | 36 | 16 |
| **31415926 × 27182818: digits as coefficients** | 16 | 96 | 72 |

At these sizes the direct method wins easily, and a complex multiplication is four real
ones besides. The balance turns as n grows, because n² grows much faster than n log n:
for two polynomials of 512 terms it is 262,144 multiplications against about 16,000, and
for a million terms it is many minutes against a fraction of a second. Memory is the
arrays; the transform itself works in place.

## Pitfalls

- **Too short a length.** The values describe the product only if n is at least the
  number of its coefficients. With fewer points, the high coefficients wrap around and
  are added onto the low ones, with no error raised.
- **Forgetting to divide by n.** The way back uses the roots turned the other way and
  divides by n, here by halving in every butterfly. Leave out the division and every
  coefficient is n times too large.
- **Rounding error that grows.** The error grows with n and with the size of the
  coefficients. For long products of large numbers it can pass a half, and then a digit
  is silently wrong. Big-number libraries split numbers into small pieces, use extra
  precision, or switch to a transform over whole numbers modulo a prime, which is exact.
- **Roots computed by repeated multiplication.** Getting `wᵏ` by multiplying `w` by
  itself k times is cheaper than a cosine and a sine for each, but the errors pile up.
  This version computes every root directly.
- **Carrying too early.** In **31415926 × 27182818: digits as coefficients** the array
  `product` first holds 48, 22, 122, 77, ...: sums of digit products, not digits. Only then
  are the tens carried upwards, giving 853973398759468. The extra zero digit appended to
  the first number leaves room for the last carry.
- **Floating point that differs between machines.** Library sines and cosines may differ
  in the last bit from one platform to the next. That is harmless for one product, but
  here eight languages must produce identical traces, so the code uses its own `fmath`
  functions built from exactly rounded operations.

## In practice

The complex transform is the tool for measured data, where a small rounding error does not
matter: the spectrum of a sound, filtering, radar, and convolution in general, as in
**Convolution**. Close relatives of it are at the centre of image and audio compression.
Libraries such as FFTW and the one inside NumPy add many refinements: tables of roots
computed once, stages that combine four or eight entries at a time, and methods for
lengths that are not powers of two.

Where the answer must be exact, the same reordering and butterflies run on whole numbers
modulo a prime p chosen so that some number has powers that first return to 1 at exactly
the n-th: the number-theoretic transform. Big-number libraries such as GMP use transforms
for their largest operands, after **Karatsuba multiplication** and its relatives have
served the middle sizes. The lattice-based encryption and signature standards ML-KEM and
ML-DSA multiply polynomials with butterflies like these, modulo 3329 and 8380417.
