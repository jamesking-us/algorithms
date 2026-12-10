## The idea

Given a prime `p`, a base `a` and a target `b`, the discrete logarithm problem asks for an
exponent `x` with `aˣ ≡ b (mod p)`. Trying `x = 0, 1, 2, …` takes up to `p` steps.
Baby-step giant-step, due to Daniel Shanks, takes about `√p` steps and `√p` memory.

Choose `m = ⌈√p⌉` and write the unknown as `x = i · m + j`, with `i` and `j` both below `m`.
Then `aˣ = b` becomes

`aʲ ≡ b · a^(−m·i) (mod p)`.

The left side takes only `m` values. Compute them all, the baby steps `a⁰, a¹, …, a^(m−1)`,
and store each in a hash table with its exponent `j`. Then walk the right side: start at
`b` and multiply by `a^(−m)` again and again. Each of these giant steps moves the exponent
back by `m`. Look each one up in the table. The first hit gives `x = i · m + j`.

On screen, the hash table `baby steps` holds each value `aʲ` (its key) with `j`, in the
bucket given by `aʲ` modulo the number of buckets. The table `steps` shows the baby steps in its first row and the giant steps in
its second. Giant steps that miss turn blue, and when one hits, it and the baby step it
equals are marked as the answer.

## Why it works

Every exponent from 0 to `m² − 1` is `i · m + j` for exactly one pair with `0 ≤ i, j < m`,
and `m² ≥ p` covers every exponent that matters, since `a^(p−1) = 1` by Fermat's little
theorem. So if a solution exists, some giant step `i` equals some baby step `j`. Taking the
giant steps in order, and keeping the smallest `j` for each value, finds the smallest `x`.

**2^x ≡ 59 (mod 101): the steps meet at x = 29** has `m = 11`. The baby steps are 1, 2, 4,
8, 16, 32, 64, 27, 54, 7, 14 (128 is 27 modulo 101). The inverse of `2¹¹` modulo 101 is 83,
so the giant steps are 59, then 59 · 83 ≡ 49, then 49 · 83 ≡ 27. The value 27 is the baby
step `j = 7`, at giant step `i = 2`: `x = 2 · 11 + 7 = 29`, and indeed `2²⁹ mod 101 = 59`.

The inverse comes from Fermat again: `a^(p−2)` is `a⁻¹` modulo a prime, and its `m`-th power
is `a^(−m)`, both found by fast exponentiation.

## Cost

Building the table takes `m ≈ √p` multiplications and insertions, and at most `m` giant
steps follow, each one multiplication and one lookup. So the time is `O(√p)` with a hash
table, and the memory `O(√p)`. **2^x ≡ 7 (mod 101): b is itself a baby step** stops at the
very first giant step, because `7 = 2⁹` is in the table. **2^x ≡ 51 (mod 101): the answer
is near the end** needs ten giant steps: `x = 99 = 9 · 11 + 0`. Compare 99 multiplications
for trying every exponent.

With `p` near 2⁶⁰, `√p` is about a billion: feasible in time, but the table needs gigabytes.

## Pitfalls

- **Repeats among the baby steps.** If `a` has a small order, `aʲ` comes round again.
  **5^x ≡ 2 (mod 31): no solution, and repeats** has baby steps 1, 5, 25, 1, 5, 25, because
  `5³ = 125 ≡ 1`. The repeats (grey) are not stored again, so the table keeps the smallest
  exponent. Here `5^(−6) ≡ 1`, so every giant step is 2, and none of them is in the table:
  2 is not a power of 5 modulo 31.
- **No solution.** If `b` is not a power of `a`, all `m` giant steps miss. The method
  reports this; it never loops for ever.
- **Rounding `√p` down.** With `m · m < p` some exponents are never reached. Compute `m`
  with whole numbers.
- **Non-prime moduli.** For a composite modulus `n`, `a` must be coprime to `n` to have an
  inverse, which then comes from the extended Euclidean algorithm, and `n` replaces `p` in
  the size of the search.

## In practice

The security of Diffie-Hellman and of DSA rests on discrete logarithms being hard. Baby-step
giant-step is the generic attack, so groups are chosen with a size near 2²⁵⁶ or more, where
`√p` steps are hopeless. Pollard's rho method has the same `O(√p)` running time with almost no
memory and is preferred for large problems. When the group order `p − 1` has only small prime
factors, the Pohlig-Hellman algorithm splits the problem into small ones, each solved by
baby-step giant-step; that is why safe primes, with `p − 1 = 2q` for a prime `q`, are used.
The same idea, splitting an exponent into a fast and a slow part and meeting in the middle,
appears in meet-in-the-middle attacks on double encryption.
