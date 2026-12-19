## The idea

Euler's totient `φ(n)` counts the numbers from 1 to `n` that share no factor with `n`. For
`n = 30` those are 1, 7, 11, 13, 17, 19, 23 and 29, so `φ(30) = 8`. It is the number of
remainders modulo `n` that have an inverse, which is why it appears in Euler's theorem
and in RSA.

Counting with a greatest common divisor for every number would take `n` steps. There is a
formula instead: start from `n` and, for every prime `p` that divides `n`, keep the fraction
`(p − 1)/p`:

`φ(n) = n · (1 − 1/p₁) · (1 − 1/p₂) · …`

Each input shows it twice.

**One number, from its factors.** The table `factors of n` starts with `φ = n` in the row
`start`. Trial division looks for the primes of `n` from 2 upwards. Each prime found gets a
row: the prime `p`, how many times it divides `n` (`power`), and `φ` after it is multiplied by
`(p − 1)/p`. The last `φ` is the answer. In **φ(30) from 2 · 3 · 5, then a sieve up to 30**
the column reads 30, 15, 10, 8. The power does not matter to `φ`: 36 = 2²·3² in
**φ(36) = 12, then a sieve up to 60** goes 36, 18, 12, exactly as 6 would go 6, 3, 2, only
six times larger.

**Every number at once, by a sieve.** The table `phi` holds the numbers ten to a row, so
`k` sits under row label plus column label (30 is in row `30`, column `+0`), and it starts
with `phi[k] = k`. The sieve walks `p` upwards. If `phi[p]` still equals `p`, nothing
smaller has touched it, so `p` is prime and turns green. Then every multiple of `p`,
including `p` itself, is multiplied by `(p − 1)/p`. Watch the cells: each prime cuts its
multiples down, so `phi[30]` drops from 30 to 15, 10 and 8 as 2, 3 and 5 pass over it, the
same steps as the table above.

## Why it works

Among the numbers 1 to `n`, exactly one in `p` is a multiple of `p` when `p` divides `n`.
Striking out the multiples of `p` leaves `n · (1 − 1/p)`. For a second prime `q`, the
multiples of `q` are spread evenly among what is left, because being a multiple of `p` and
being a multiple of `q` are independent conditions modulo `n` (this is the Chinese remainder
theorem). So striking them out leaves the fraction `(1 − 1/q)` of that. Repeating for every
prime gives the formula. The numbers that survive are those divisible by none of the
primes of `n`: exactly the ones that share no factor with it.

Every division in both versions is exact. In the table, `φ` is a multiple of `p` until `p`'s
own factor `(1 − 1/p)` is applied, because `n` contains `p` and only other primes have been
divided out. In the sieve, when `p` reaches `phi[m]`, the value is `m` with some smaller
primes `q` replaced by `q − 1`, and `p` still divides it. That is why the code divides first
and multiplies after, `phi / p * (p − 1)`: the product never exceeds the value already
stored.

Trial division stops when `p · p` passes what is left of `n`. If something larger than 1 is
left, it has no factor up to its square root, so it is a prime and gets the last row.
**φ(2147483646): seven prime factors** finds 2, 3, 7, 11, 31 and 151 this way and is left
with 331. **φ(2147483647): a prime, so φ = n − 1** tries every `p` up to 46340, finds
nothing, and records the whole number as its only prime.

## Cost

Factorising one number by trial division takes `O(√n)` divisions. That is fast up to 2³¹
(at most 46340 trial divisors) and hopeless for numbers of hundreds of digits, which is why
`φ` of an RSA modulus is safe to publish only if the factors are not.

The sieve does `n/p` updates for each prime `p ≤ n`, so `n · Σ 1/p = O(n log log n)` in all,
the same as the sieve of Eratosthenes. It gives `φ` of every number up to `n` at once,
which is far cheaper than factorising each.

| Input | Sieve up to | Primes found | Writes to `phi` |
|---|---|---|---|
| **φ(30) from 2 · 3 · 5, then a sieve up to 30** | 30 | 10 | 43 |
| **φ(36) = 12, then a sieve up to 60** | 60 | 17 | 96 |

## Pitfalls

- **Overflow in `p · p`.** For a prime near 2³¹, trial division runs `p` past 46340, and
  `p · p` passes 2³¹. The C, C++, C#, Go, Java and Rust versions
  compute it in 64 bits; in TypeScript it is a double, which holds it exactly.
- **Multiplying before dividing.** `phi * (p − 1) / p` can overflow even when the answer
  fits. `phi / p * (p − 1)` is exact and never grows.
- **Counting a prime twice.** Divide `p` out completely before moving on; otherwise a
  square factor such as 2² in 36 would apply `(1 − 1/2)` twice.
- **Forgetting the last prime.** After the loop, a leftover above 1 is a prime factor
  larger than the square root of `n`. Without the final check, `φ(2147483646)` would be
  missing the factor 331.
- **`φ(1)` is 1**, not 0: the number 1 shares no factor with itself.

## In practice

`φ` is the exponent in Euler's theorem, `a^φ(n) ≡ 1 (mod n)` for `a` coprime to `n`,
which makes RSA decryption work and lets modular inverses be computed as `a^(φ(n) − 1)`.
It counts the fractions with denominator `n` in lowest terms (Farey sequences), and the
generators of a cyclic group of order `n`. Competitive programmers use the sieve to
tabulate `φ` for a million numbers in a fraction of a second; a variant that also stores
each number's smallest prime factor (a linear sieve) computes `φ` and factorises at the
same time.
