## The idea

Trial division finds a factor `p` of `n` after about `p` divisions. Pollard's rho finds it
after about `√p` steps, without ever dividing by a candidate.

Take the sequence `x₀ = 2, xᵢ₊₁ = xᵢ² + c (mod n)`. It looks random, and since there are only
`n` possible values it must eventually repeat, after which it cycles forever. Drawn out, the
tail leading into the cycle looks like the Greek letter ρ, which gives the method its
name.

Now look at the same sequence modulo a prime factor `p` of `n` that we do not know yet. It
has only `p` possible values, so it starts repeating much sooner, after about `√p` steps by
the birthday paradox. When two terms `xᵢ` and `xⱼ` agree modulo `p` but not modulo `n`, `p`
divides `xᵢ − xⱼ` and `n` does not, so `gcd(|xᵢ − xⱼ|, n)` is a factor of `n` other than 1 and
`n`.

To find such a pair without storing the sequence, use Floyd's tortoise and hare: `x` takes
one step at a time and `y` two, so in row `i` of the table `x = xᵢ` and `y = x₂ᵢ`. Once both
are inside the cycle modulo `p`, the gap between them shrinks by one each step and they must
meet. Each row shows `x`, `y`, `|x − y|` and the gcd of that gap with `n`. While the gcd is 1,
carry on.

In **8051 = 83 × 97: found in three steps** the third row has `x = 677`, `y = 871`, a gap of
194 = 2 · 97, and the gcd is 97. After the factor is found, the last two columns show
`x` and `y` modulo 97: 95 and 95. The two runners met modulo 97 at step 3, while modulo 8051
they were still 194 apart.

## Why it works

Write `p` for the smallest prime factor of `n`. The map `x ↦ x² + c` is compatible with
reduction modulo `p`: reducing first and then stepping gives the same as stepping and then
reducing. So the sequence modulo `p` is the same kind of sequence on the smaller set of
`p` values, and it enters a cycle after `O(√p)` steps on average, if `x² + c` behaves like a
random function. No proof of that is known, but it holds up well in practice.

Floyd's method finds the cycle: if the tail has length `μ` and the cycle length `λ`, then at
the first `i ≥ μ` that is a multiple of `λ`, `xᵢ` and `x₂ᵢ` are the same point of the cycle.
That happens by `i = μ + λ`, so the number of rows is `O(√p)` too.

The attempt fails when the sequences close their cycles modulo every prime of `n` at the
same step: then `x = y` exactly, the gap is 0 and the gcd is `n` itself. That is what
happens in **3149: c = 1 fails, c = 2 finds 47**: at step 8 both runners are at 2132, and the
gcd cell is marked as ruled out. Changing `c` gives a different, unrelated sequence; with
`c = 2` the runners meet modulo 47 at step 6 (both at 11 in the last two columns) while
modulo 67 they are still apart.

## Cost

Each step costs three evaluations of `x² + c` and one gcd, about `O(log n)` work with
numbers that fit in a machine word. The expected number of steps is `O(√p)` for the smallest
prime factor `p`, which is at most `O(n^¼)` because `p ≤ √n`. Trial division needs `O(p)`
divisions, up to `O(√n)`.

| Input | Smallest factor | √p | Steps with the winning c |
|---|---|---|---|
| **8051 = 83 × 97: found in three steps** | 83 | 9.1 | 3 (finds 97) |
| **3149: c = 1 fails, c = 2 finds 47** | 47 | 6.9 | 8 failed, then 6 |
| **10403 = 101 × 103** | 101 | 10.0 | 9 |
| **2147479429 = 307 × 6995047: 17 steps, about √307** | 307 | 17.5 | 17 |

The last row is the point of the method: trial division would need about 150 odd divisors
to reach 307, Pollard's rho needs 17 steps. Rho does not care how large the other factor
is, only how small the smallest one is.

## Pitfalls

- **Prime `n`.** If `n` is prime every attempt ends with gcd `n`. Test with Miller-Rabin first;
  the code here caps the attempts at 20.
- **Even `n`.** A factor of 2 is found by looking at the last bit; spending a rho attempt on
  it is waste. Divide out the 2s first. The inputs here are odd.
- **`c = 0` and `c = −2`.** `x²` and `x² − 2` have special structure (iterating them gives
  powers and Chebyshev-like sequences) and cycle badly. Use other values.
- **Overflow.** `x · x` for `x` below `n` needs twice the bits of `n`. With `n` below 2³¹ a
  64-bit product suffices; for 64-bit `n` the product needs 128 bits or Montgomery
  multiplication.
- **The factor found may be composite**, for example if two primes of `n` close their cycles
  together. Factoring completely means recursing on `d` and `n/d`.

## In practice

Pollard's rho, published in 1975, is the standard way to split off factors of up to about
twenty digits, and it is what factoring utilities such as GNU `factor` use after trial
division and before heavier methods. Brent's 1980 variant replaces Floyd's method with a
cheaper cycle search and multiplies many gaps together before each gcd, so most steps cost
one modular multiplication. The elliptic-curve method takes over for factors of 20 to 60
digits, and the quadratic and number field sieves for numbers whose smallest factor is
still larger, such as RSA moduli. The same rho idea also computes discrete logarithms in
about `√p` steps, which is why Diffie-Hellman and elliptic-curve groups must have a large
prime order.
