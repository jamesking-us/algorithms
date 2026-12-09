## The idea

Trial division proves a number prime by failing to find a divisor, which takes about `√n`
attempts. The Miller-Rabin test asks a different question: does `n` behave the way every
prime must? One clear failure proves that `n` is composite, without finding a factor.

Take an odd `n` and write `n − 1 = d · 2ˢ` with `d` odd. The variables `d` and `s` show the
halving, and the caption sums it up: for 337 it reads `337 − 1 = 21 × 16`.

Then pick a base `a` and compute a chain of powers modulo `n`:

`a^d, a^(2d), a^(4d), …, a^(d · 2^(s−1))`.

Each is the square of the one before. In the `powers` table a row belongs to a base and the
columns are labelled with these exponents. The first entry comes from fast exponentiation
and every later entry in a row costs one squaring.

A base **passes** if its first entry is 1, or if any entry equals `n − 1`. The row stops
there and the cell turns green. Otherwise the row runs to its last column, the last cell
turns grey, and the base joins `witnesses`: it has shown that `n` is composite.

This version tries the bases 2, 3, 5 and 7. If none is a witness, `n` is prime.

## Why it works

Two facts about a prime `p`. Fermat's little theorem: `a^(p−1)` leaves remainder 1 for
every `a` that `p` does not divide. And 1 has only two square roots modulo a prime, 1 and
`p − 1`, because `p` dividing `x² − 1 = (x − 1)(x + 1)` must divide one of the factors.

Squaring the last entry of a row once more gives `a^(n−1)`. If `n` is prime that is 1. Now
read the row backwards from there. Each entry is a square root of the next. As long as the
entries are 1 the one before must be 1 or `n − 1`. So either the row is 1 all the way back
to its first entry, or the entry before the first 1 is `n − 1`. Those are exactly the two
ways to pass. A row that does neither cannot come from a prime.

Choose **337 is prime** to see both: base 2 starts at 1, and the other rows reach 336.

A composite number can still pass for some bases, called liars. In **121** the base 3 gives
1 at once, although 121 is 11 × 11. But at most a quarter of the possible bases are liars
for any odd composite, and base 2 is a witness here.

## Cost

A base costs one modular exponentiation, about `log₂ n` squarings and multiplications, and
the chain adds fewer than `log₂ n` more. With `k` bases that is **O(k log n)**
multiplications modulo `n`. Trial division needs up to `√n` divisions: for a number near
2³¹ that is about 46,000 against at most a few hundred here.

The table is drawn for the lesson. The algorithm keeps only the current power.

This version runs every base so that all the rows can be compared. Real code stops at the
first witness.

## Pitfalls

- **Stopping at Fermat's test.** Checking only that `a^(n−1)` is 1 is fooled by Carmichael
  numbers, which pass for every base that shares no factor with them. Choose
  **561, a Carmichael number**, the smallest. The row of base 2 ends 67, 1. That 1 is all
  Fermat's test would look at. But the entry before it is 67 and not 560: a square root of 1
  that no prime allows.
- **Trusting one base.** Choose **2047 fools base 2 but not base 3**: 2047 is 23 × 89, but
  base 2 passes. Base 3 is a witness.
- **How far four bases reach.** The bases 2, 3, 5 and 7 give the right answer for every
  number below 3,215,031,751, which covers the numbers this version accepts. Beyond that
  more bases are needed. The first twelve primes are enough for every 64-bit number.
- **Overflow.** Squaring a remainder needs twice as many bits as `n`. Here `n` is below 2³¹
  so the product fits in 64 bits. For a 64-bit `n` the product needs 128 bits.
- **Bases that are not smaller than `n`.** A base equal to `n` gives a row of zeros and would
  call the primes 3, 5 and 7 composite. This version uses only the bases below `n`, and
  deals with even numbers before the test.

## In practice

For numbers of a fixed size, a fixed list of bases makes the test exact, as here. For the
numbers of hundreds of digits used in cryptography no such list is known, so the bases are
chosen at random. Each round that passes cuts the chance of a composite slipping through
by at least a factor of four, and forty rounds leave less chance than a hardware fault.

Generating an RSA key means testing thousands of random candidates this way, after cheap
trial division by small primes. OpenSSL, Java's `BigInteger.isProbablePrime` and GMP's
`mpz_probab_prime_p` all use Miller-Rabin, the last two together with a Lucas test, a
combination for which no failing composite is known.

Random bases also matter when the number comes from an adversary, who could otherwise
prepare a composite that passes a known list.
