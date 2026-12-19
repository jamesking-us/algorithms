## The idea

The sieve of Eratosthenes keeps a flag for every number up to `n`. To find the primes
between, say, 10¹² and 10¹² + 10⁶ that would mean a trillion flags for a million answers.
The segmented sieve needs only two small things:

1. **The base primes**: every prime up to `√high`. A composite number up to `high` always
   has a prime factor no larger than its square root, so these are the only primes whose
   multiples need crossing out. They are found with the ordinary sieve, in the table `base`.
2. **One block at a time.** The range from `low` to `high` is cut into blocks of `block`
   numbers, the rows of the table `segments`. For each block, a fresh array of `block`
   flags is enough: for every base prime `p`, jump straight to its first multiple in the
   block and cross out every `p`-th number from there. Whatever is left standing in the
   block is prime.

The call stack shows the block being sieved, `lo` to `hi`. `p` is the base prime at work and
`first multiple` is where it starts in this block: the smallest multiple of `p` that is at
least `lo`, or `p · p` if that is larger. Grey cells are crossed out, green cells are
primes.

In **1000 to 1099, in blocks of 20**, `√1099` rounds down to 33, so eleven base primes
from 2 to 31 do all the work. In the first block, 1000 to 1019, the prime 7 starts at 1001
and the prime 31 at 1023, past the block, so 31 does nothing there.

## Why it works

Every composite `m ≤ high` has a prime factor `p ≤ √m ≤ √high`, so `p` is a base prime and
`m` is a multiple of `p` at least `p · p`. The block containing `m` crosses out every
multiple of `p` from the first one in the block, so `m` is crossed out. A prime `m` is a
multiple only of 1 and itself; it is crossed out only if it is a multiple of some base
prime `p` that is at least `p · p`, which would make it composite. So exactly the composites
are crossed out.

Starting at `p · p` rather than at the first multiple matters only when the range reaches
down to the base primes. In **0 to 59: the base primes are in the range too**, the primes
2, 3, 5 and 7 are themselves in the first block; starting at their squares keeps them from
crossing themselves out. 0 and 1 are blank: they are neither prime nor composite.

The square root must be exact. **120 to 169 = 13²: the square root must be exact** ends on a
perfect square: 169 is composite only because of 13, and 13 is a base prime only if
`√169` comes out as 13. The code computes it with Newton's method on whole numbers, which
never rounds. A floating-point square root is correct here, but not always for large 64-bit
numbers: for `(2²⁶ + 1)² − 1` a double gives 67108865 when the true integer root is
67108864. A root one too large only adds a base prime that does nothing. A root one too
small would leave out the largest base prime, and its square would be reported as prime.

## Cost

Sieving the range costs about `(high − low) · log log high` crossings, the same per number as
the ordinary sieve, plus `O(√high)` to find the base primes. For each block, every base prime
up to the block's square root needs one division to find its first multiple, so very small
blocks waste time on that bookkeeping.

Memory is the point: `O(√high)` for the base primes and `O(block)` for the flags, instead of
`O(high)`.

| Input | Range | Base primes | Crossings | Primes found |
|---|---|---|---|---|
| **1000 to 1099, in blocks of 20** | 100 numbers | 11 (up to 31) | 156 | 16 |
| **0 to 59: the base primes are in the range too** | 60 numbers | 4 (up to 7) | 54 | 17 |
| **120 to 169 = 13²: the square root must be exact** | 50 numbers | 6 (up to 13) | 65 | 9 |

There are more crossings than composites because a number is crossed out once for each
of its prime factors up to `√high`: 1001 = 7 · 11 · 13 is crossed three times.

## Pitfalls

- **An inexact square root.** `(int) sqrt(high)` in floating point is only as good as the
  rounding of `high` to a double and of the root. Near squares of large numbers it can be
  off by one, and if it is ever too small, a composite such as `q²` for the largest base
  prime `q` slips through as prime. An integer square root removes the question.
- **Crossing out a base prime.** If the range contains base primes, start each prime at
  `max(p · p, first multiple)`. Starting at the first multiple would cross out `p` itself.
- **0 and 1.** They are not crossed out by any prime, so they must be excluded by hand.
- **Overflow near the top of the range.** With `high` close to 2³¹ − 1, `lo + block`, the
  rounded-up first multiple, and `multiple + p` can all pass 2³¹. The C, C++, C#, Go, Java
  and Rust versions keep positions in 64 bits; TypeScript numbers are doubles, exact far
  beyond 2³¹.
- **Rounding the first multiple.** The first multiple of `p` at or above `lo` is
  `⌈lo / p⌉ · p`, computed in integers as `(lo + p − 1) / p · p`. Rounding down instead
  starts before the block.

## In practice

Segmented sieves are how primes are enumerated at scale: the record computations of the
prime-counting function and searches for prime gaps sieve ranges near 10¹⁸ and beyond,
one cache-sized block at a time, often on many cores in parallel, since blocks are
independent once the base primes are known. Even when the whole range would fit in
memory, a block that fits in the processor's cache makes the ordinary sieve several times
faster. Libraries such as primesieve combine segmentation with a wheel that skips the
multiples of 2, 3 and 5 entirely.
