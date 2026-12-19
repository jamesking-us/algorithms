## The idea

A puzzle from Sunzi's mathematical manual, from around the fourth century: find a number
that leaves 2 when divided by 3, 3 when divided by 5, and 2 when divided by 7. Each
condition is a congruence `x ≡ a (mod m)`: `x` leaves remainder `a` when divided by `m`.
The table `congruences` lists them, one row each.

The method merges the congruences two at a time. After merging the first `i`, every
solution so far has the form `x + M·k`: one solution `x`, and the step `M` between
solutions, the least common multiple of the moduli used. To add the next congruence
`≡ a (mod m)`, find the `k` for which `x + M·k` also leaves `a` when divided by `m`. That is
the congruence `M·k ≡ a − x (mod m)`, a single unknown with a single modulus, and extended
Euclid solves it.

The table `combined` has a row per merge. Column `g` is `gcd(M, m)`, `inverse` is the inverse
of `M/g` modulo `m/g` from extended Euclid, `k = ((a − x)/g) · inverse` reduced modulo `m/g`,
and the new `x` and `M` are `x + M·k` and `M/g · m`.

In **Sunzi's puzzle: remainders 2, 3, 2 by 3, 5, 7** the first row is `x = 2, M = 3`.
Merging `x ≡ 3 (mod 5)`: the inverse of 3 modulo 5 is 2, so `k = (3 − 2) · 2 = 2`, giving
`x = 2 + 3·2 = 8` and `M = 15`. Merging `x ≡ 2 (mod 7)`: 15 leaves 1 modulo 7, so its
inverse is 1, and `k = (2 − 8) · 1`, which is 1 modulo 7. So `x = 8 + 15 = 23`, `M = 105`. At
the end, the column `x mod m` divides 23 by each modulus and gets back 2, 3 and 2.

## Why it works

**Coprime moduli.** If `M` and `m` share no factor, `M` has an inverse `u` modulo `m`
(`M·u ≡ 1`), and `k = (a − x)·u` makes `M·k ≡ a − x`. Every `x + M·k` already satisfies the
earlier congruences, because they all have moduli dividing `M`, so the new `x` satisfies
them all. Two solutions differ by a multiple of `M` and of `m`, hence of `M·m`, so the new
step is `M·m`. This is the theorem itself: for pairwise coprime moduli there is exactly one
solution below their product.

**Moduli that share a factor.** With `g = gcd(M, m)` greater than 1, `M·k` and `m` are both
multiples of `g`, so `M·k − (a − x)` can be a multiple of `m` only if `g` divides `a − x`. If it
does, divide everything by `g`: `(M/g)·k ≡ (a − x)/g (mod m/g)`, where now `M/g` and `m/g` are
coprime and the inverse exists. `k` is only determined modulo `m/g`, and the new step is
`lcm(M, m) = M/g · m`.

**Moduli 12, 18 and 8 share factors** shows both steps. Merging `x ≡ 4 (mod 18)` into
`x ≡ 10 (mod 12)` has `g = 6`, and `4 − 10 = −6` is a multiple of 6, so it works: `x = 22`,
`M = 36` rather than 216. Merging `x ≡ 6 (mod 8)` has `g = 4` and `k = 0`: 22 already leaves
6, and only the step grows, to 72.

**No solution: an odd x cannot be 2 modulo 6** merges `x ≡ 3 (mod 4)` and `x ≡ 5 (mod 9)` into
`x ≡ 23 (mod 36)`, then meets `x ≡ 2 (mod 6)`. Here `g = 6` does not divide `2 − 23 = −21`, and
the `g` cell is marked as ruled out. The reason is visible without algebra: `x ≡ 3 (mod 4)` makes `x` odd,
and `x ≡ 2 (mod 6)` makes it even.

## Cost

Each merge runs extended Euclid on `M` and `m`, which takes `O(log m)` divisions, and a few
multiplications. For `k` congruences that is `O(k log M)` in all, where `M` is the final
modulus. Trying the candidates `x, x + M, x + 2M, …` one by one would take up to `m` steps per
merge instead; for **Three moduli near 1000: the product is above two billion** that is the
difference between 2003 tries and a dozen divisions.

| Input | Merges | Final modulus |
|---|---|---|
| **Sunzi's puzzle: remainders 2, 3, 2 by 3, 5, 7** | 2 | 105 |
| **Moduli 12, 18 and 8 share factors** | 2 | 72 |
| **No solution: an odd x cannot be 2 modulo 6** | 1, then a failure | |
| **Three moduli near 1000: the product is above two billion** | 2 | 2144309647 |

## Pitfalls

- **Overflow.** The intermediate product `M·k` is nearly as large as the new modulus, and
  `((a − x)/g) · inverse` is nearly `(m/g)²`. With the final modulus below 2³¹, 64-bit
  arithmetic suffices; in general it needs numbers twice as wide as the answer, or
  arbitrary precision.
- **Negative remainders.** `a − x` is often negative, and in C, C++, C#, Go, Java, Rust and
  TypeScript the `%` operator then returns a negative result. The code reduces with
  `((value % m) + m) % m` before multiplying. Python's `%` would be correct on its own, but
  writing it the same way keeps the eight versions alike.
- **Assuming coprime moduli.** The textbook formula `x = Σ aᵢ·Mᵢ·(Mᵢ⁻¹ mod mᵢ)`, with
  `Mᵢ = M/mᵢ`, needs every pair of moduli to be coprime. It silently gives a wrong answer for
  12, 18 and 8. Merging two at a time with `g` handles every case and detects the
  impossible ones.
- **Unreduced inputs.** The code expects `0 ≤ a < m`. A remainder given as 14 modulo 12 must
  first be reduced to 2.

## In practice

RSA decryption uses the theorem to run two exponentiations modulo `p` and `q`, each with
half-length numbers, and combine the results, about four times faster than working modulo
`n`. Number-theoretic transforms and big-integer libraries multiply modulo several primes
that each fit a machine word and reconstruct the full product with it. Calendar
calculations (the Julian period combines cycles of 28, 19 and 15 years), secret sharing
and some error-correcting codes rest on the same idea: a number is determined by its
remainders modulo coprime numbers whose product exceeds it.
