## The idea

Write down the numbers from 2 to `n`. The first one, 2, is prime. Cross out every multiple
of it. The next number still standing is 3: it is prime, so cross out its multiples. Carry
on like that. Every number that is reached without having been crossed out is prime.

No division is ever done. The sieve finds all the primes at once by removing everything
that is not one.

Green cells are primes and grey cells are crossed out. `p` is the prime whose multiples are
being crossed out. Notice where each round begins: not at `2p` but at `p × p`.

## Why it works

When the loop reaches a number `p`, every number that has a prime factor smaller than `p`
has already been crossed out.

So if `p` is still standing, it has no prime factor smaller than itself, which makes it
prime. Crossing out its multiples then keeps the statement true for the next number.

The same statement explains the starting point. A multiple of `p` below `p × p` is `p`
times something smaller than `p`, so it has a smaller prime factor and is already grey.

It also explains why the work ends early. Once `p × p` is larger than `n` there is nothing
left to cross out, and every number still standing is prime. In **Up to 100** only 2, 3, 5
and 7 cross anything out. The other 21 primes just turn green.

## Cost

A prime `p` crosses out about `n / p` numbers. Summed over the primes this comes to
`O(n log log n)`, which for any `n` you can store is a small multiple of `n`. In
**Up to 100** there are 104 crossings for 99 numbers: 49, 31, 16 and 8.

Some numbers are crossed out more than once. Watch 30, which is hit by 2, by 3 and by 5.

The sieve needs one flag per number, so memory, not time, is what limits it.

## Pitfalls

- **1 is not a prime.** Its cell is left blank and the sieve starts at 2.
- **`p × p` can overflow.** With 32-bit integers the product is wrong as soon as `p` passes
  46,340. Compute it in 64 bits.
- **Starting each round at `2p`** is correct but repeats work already done.
- **Sieving to test one number** is wasteful. For a single number, try dividing by
  everything up to its square root, or use the Miller-Rabin test.
- **Large limits.** A flag for every number up to 10¹² does not fit in memory. A segmented
  sieve works through the range in blocks, using only the primes up to the square root.

## In practice

Choose **Up to 60, in six columns**: apart from 2 and 3, every prime falls in the first or
the fifth column, because every number in the other columns is divisible by 2 or by 3. Fast
sieves use this to skip those numbers entirely, starting with all the even ones.

Sieves produce the tables of small primes that other number-theoretic code starts from. A
variant that stores each number's smallest prime factor, instead of a flag, factorises any
number in the table almost immediately. Cryptography needs primes of hundreds of digits,
far beyond any sieve, and finds them with randomised tests.
