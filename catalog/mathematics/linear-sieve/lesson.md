## The idea

The sieve of Eratosthenes crosses out the multiples of each prime, so a number with several
prime factors is crossed out several times. The linear sieve, also called Euler's sieve,
arranges the work so that every composite number is crossed out exactly once, by its
smallest prime factor.

It visits each number `i` from 2 to `n` in turn. If nothing has crossed `i` out, `i` is
prime and joins the list of primes. Then, whether `i` is prime or not, it crosses out
`p · i` for the primes `p` found so far, smallest first, and stops at the first `p` that
divides `i`.

On screen, `numbers` shows 1 to `n` with 1 left blank: the cell of the current `i` is
highlighted, primes turn green and crossed-out numbers grey. The bars, `primes`, fill from
the left as primes are found; each read of a bar is the loop trying the next `p`, and the
bar that divides `i` lights up just before the loop stops. The table `smallest factor`
receives, for every number, the prime that crossed it out (a prime gets itself). Its row
label plus its column label is the number in that cell.

## Why it works

Write a composite `c` as `p · i`, where `p` is its smallest prime factor. This pair is
unique, and `p` is no larger than any prime factor of `i`. The sieve crosses `c` out when it
reaches `i` and tries `p`, and at no other time:

- When it reaches `i`, the primes it tries are those up to the smallest prime factor of
  `i`, because it stops at the first one that divides `i`. Our `p` is among them.
- Any other pair `q · i'` with `q · i' = c` has `q` larger than the smallest prime factor
  of `i'`, so the loop for `i'` stops before it gets to `q`.

That is the reason for the stop. In **Up to 30, against Eratosthenes**, at `i = 4` the loop
crosses out 8 with `p = 2` and stops because 2 divides 4. Going on to `p = 3` would cross out
12, but the smallest factor of 12 is 2, not 3: 12 is left for `i = 6`, which crosses it out
with `p = 2`.

Every number below `i` has been visited by the time the loop reaches `i`, and every
composite `c = p · j` has `j < c`. So a number still standing when it is reached is prime.

## Cost

Each composite is crossed out once and each number is visited once, so the sieve takes
`O(n)` steps. Each `i` also reads one bar that ends its loop, either the prime that divides
it or the first `p` with `p · i > n`. In **Up to 60** the 42 composites take exactly 42
crossings. The second table in **Up to 30, against Eratosthenes** runs the sieve of
Eratosthenes on the same numbers and counts how often each is crossed out. It makes 24
crossings for 19 composites: 12, 18 and 24 are hit twice and 30 three times, once for each
of 2, 3 and 5.

Memory is one entry per number, and here the entries hold the smallest prime factor, not just
a flag.

## Pitfalls

- **Forgetting the stop.** Without `if i % p == 0: break` the sieve is still correct but
  crosses numbers out more than once, and the smallest-factor table gets overwritten with
  larger factors.
- **Testing `p · i > n` after crossing out.** The check comes first; otherwise the code
  writes past the end of the table.
- **Overflow.** `p · i` can exceed a 32-bit integer for large `n`; compute it in 64 bits.
- **Expecting it to be faster.** `O(n)` beats `O(n log log n)` on paper, but `log log n` is
  below 4 for any `n` you can store. Eratosthenes touches memory in simple strides and
  often runs faster in practice. The linear sieve's real advantage is the table of smallest
  factors.

## In practice

The smallest-factor table factorises any number up to `n` in a few steps: divide by its
smallest factor, look up the quotient, and repeat. Choose **Up to 48, in six columns** and
read off 48 = 2 · 24 = 2 · 2 · 12 = … from the table. The same loop computes
multiplicative functions such as Euler's totient, the Möbius function or the number of
divisors for every number up to `n` at once, because each composite is reached exactly once
and from a known pair `p · i`. This is common in competitive programming. For very large
ranges, segmented versions of Eratosthenes' sieve remain the standard.
