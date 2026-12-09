## The idea

Alice and Bob want a shared secret number, but every message between them is overheard.
Diffie-Hellman lets them agree on one anyway.

1. They agree in public on a prime `p` and a number `g`. These are the first two cells of
   the table `public`, which is everything an eavesdropper sees.
2. Each picks a secret exponent, `a` and `b`: the `secret` column of the table `parties`.
   The tables `bits of a` and `bits of b` show them in binary.
3. Alice sends `A = gᵃ mod p`, Bob sends `B = gᵇ mod p`. Both values go into `public`.
4. Alice raises what she received to her own secret, `Bᵃ mod p`; Bob computes `Aᵇ mod p`.
   Both get `g^(a·b) mod p`, the green `shared` cells.

Each power is computed by fast exponentiation, as in the RSA topic: the bits of the exponent
are read from the right, `square` runs through `g`, `g²`, `g⁴`, … modulo `p`, and `result` is
multiplied by `square` wherever a bit is 1 (the bit turns orange). Alice's table
`bits of a` is used twice, once for `A` and once for the shared secret; its marks are
cleared before the second use.

In **p = 23, g = 5: both arrive at 18**, Alice's secret is 4 and Bob's is 3. Alice sends
5⁴ mod 23 = 4, Bob sends 5³ mod 23 = 10. Alice computes 10⁴ mod 23 = 18, Bob computes
4³ mod 23 = 18.

## Why it works

`Bᵃ = (gᵇ)ᵃ = g^(a·b) = (gᵃ)ᵇ = Aᵇ`, and reducing modulo `p` at every step does not change the
result, because the remainder of a product depends only on the remainders of its factors.

The eavesdropper knows `p`, `g`, `A` and `B`. To get the secret they need `a` or `b`, that is,
to solve `gˣ ≡ A (mod p)` for `x`: the discrete logarithm problem. Nobody knows how to do that
efficiently for a well-chosen prime of 2048 bits; the best methods take time that grows
faster than any power of the number of bits, yet slower than exponentially. Nor is any way
known to get `g^(a·b)` from `gᵃ` and `gᵇ` without a discrete logarithm.

For a small `p` it is easy, and two inputs show it. In **p = 23 is small enough to break by
trying every exponent**, the eavesdropper fills the table `g^x` with 5¹, 5², 5³, … modulo 23
until the value equals `A = 8`, at `x = 6`. Raising `B` to 6 gives the same secret, 2, that
Alice and Bob share. Any `x` with `gˣ = A` works, not only Alice's: `Bˣ = g^(b·x) = (gˣ)ᵇ = Aᵇ`.

**g = 22 has only two powers: the secret is 1 or 22** shows why `g` matters. 22 is −1 modulo
23, so its powers are only 22 and 1, and every possible key is one of two numbers. The
eavesdropper's table stops after two entries. A good `g` generates a large subgroup, ideally
of prime order, so that `gˣ` takes as many values as possible.

## Cost

Each party does two exponentiations modulo `p`. With a `k`-bit exponent that is at most `2k`
multiplications of `k`-bit numbers, so `O(k³)` bit operations with schoolbook
multiplication.

| Input | p | Bits of a | Squarings + multiplications per power | Alice's total |
|---|---|---|---|---|
| **p = 23, g = 5: both arrive at 18** | 23 | 3 | 2 + 1 | 6 |
| **p = 2^31 − 1 with 31-bit secrets** | 2147483647 | 31 | 30 + 12 | 84 |

Trying every exponent costs up to `p − 1` multiplications: 22 for `p = 23`, but about 2³¹ for
**p = 2^31 − 1 with 31-bit secrets** and about 2²⁰⁴⁸ for a real prime. Better attacks exist
(baby-step giant-step and Pollard's rho take about `√p` steps, the number field sieve much
less), which is why real primes have thousands of bits, while 2³¹ − 1 is broken in seconds.

## Pitfalls

- **Small or badly chosen `p` and `g`.** If `p − 1` has only small prime factors, the
  Pohlig-Hellman method splits the discrete logarithm into easy pieces. Use a safe prime
  (`p = 2q + 1` with `q` prime) or a standard group, and check that `g` has large order.
- **No authentication.** An active attacker in the middle can run one exchange with Alice
  and another with Bob, and relay everything. Diffie-Hellman alone defends only against
  listening; real protocols sign the exchanged values.
- **Using the raw shared number as a key.** `g^(a·b) mod p` is not uniformly random bits. Pass
  it through a key derivation function first.
- **Reusing or leaking secrets.** A secret exponent that is reused across sessions, or
  drawn from a weak random generator, undoes everything. Fresh secrets per session also
  give forward secrecy: stealing a long-term key later does not expose old sessions.
- **Overflow.** Products of two numbers below `p` need twice the bits of `p`. Here `p` is
  below 2³¹ and products fit in 64 bits; real implementations use multi-precision
  arithmetic.

## In practice

Diffie and Hellman published the exchange in 1976; it was the first public-key method in
the open literature. It is how TLS, SSH, Signal and WireGuard set up session keys, now
mostly in its elliptic-curve form (ECDH, for example X25519), which reaches the same
security with 256-bit numbers instead of 3072-bit ones. The exponentiation, the public
values and the shared secret are the same as here; only the group in which `g` is raised to
a power changes.
