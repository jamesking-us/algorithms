## The idea

Arithmetic cannot produce random numbers, but it can produce a sequence that looks
disordered. The oldest and simplest recipe is the linear congruential generator:

`next = (a × previous + c) mod m`

There are three constants, the multiplier `a`, the increment `c` and the modulus `m`, and a
starting value called the seed.

The row `sequence` shows the seed in place 0 and then each number as it is generated. The
modulus here is 16, far too small for any use, so that the whole behaviour fits on screen.
The bar `generated` grows with the sequence.

The generator remembers nothing but its last number. So the first time a number comes
back, everything after it must come back too. At that moment the two equal bars are
highlighted. The stretch that begins at the first of them is labelled `cycle`, what
follows is labelled `repeat`, and `period` gives the length of the cycle.

In **Full period: all sixteen numbers before any repeats**, with `a = 5` and `c = 3`, the
seed 7 is followed by 6, 1, 8, 11, 10, 5, 12, 15, 14, 9, 0, 3, 2, 13, 4, and then 7 again.

## Why it works

There are two questions: how long the sequence runs before it repeats, and how random it
looks until then.

There are only `m` possible numbers, and each one determines the next. So a repeat must
come within `m` steps, and the period is at most `m`. The Hull-Dobell theorem says exactly
when the period is the full `m`, whatever the seed:

- `c` and `m` have no common factor;
- `a − 1` is divisible by every prime factor of `m`;
- `a − 1` is divisible by 4 if `m` is.

For `m = 16` that means an odd `c` and an `a` that is one more than a multiple of 4. The
first input meets all three conditions.

**An even increment: half the period, odd numbers only** changes `c` to 2. Five times an
odd number plus 2 is odd again, so from the seed 7 the even numbers can never appear. The
period is 8.

**A multiplier that shares a factor with the modulus: stuck at zero** uses `a = 6` and
`c = 0`. Every step multiplies in another factor of 2: 5, 14, 4, 8, and then 0 for ever.
Here the first four numbers never return. They are labelled `lead-in`, and the cycle has
length 1.

**Full period, and not random at all** uses `a = 1` and `c = 3`. It meets all three
conditions and visits all sixteen numbers, by counting in threes. A full period is
necessary for a good generator. It is nowhere near sufficient.

Even the first input is weaker than it looks. Its numbers are alternately odd and even
from start to finish. With a modulus that is a power of two, the lowest bit has period 2,
the lowest two bits have period 4, and so on.

## Cost

One multiplication, one addition and one remainder for each number, and one number of
state. When `m` is 2³² or 2⁶⁴ the remainder costs nothing, because machine arithmetic
already discards the overflow.

The table of first positions in the code exists only to find the cycle for the picture. A
real generator stores nothing but its last number.

## Pitfalls

- **Using the low bits.** With a power-of-two modulus they repeat very quickly. Code that
  takes `value % 2` from such a generator gets a strict alternation. Use the high bits.
- **Points on planes.** Consecutive outputs are related. Plotted as points in space, they
  fall on a small number of parallel planes. The generator RANDU, widely used in the
  1960s, put every point on one of 15 planes.
- **Predictability.** One output is the whole state, and anyone who sees it can compute
  every later number. Never use such a generator for passwords, tokens or keys. Those need
  a cryptographic generator.
- **Overflow.** `a × previous` must be computed without overflow, or with the overflow
  that the modulus intends. The C, C++, C#, Go and Java versions here multiply in 64 bits,
  which is safe for a modulus below 2³¹. The Rust version multiplies in 128 bits and the
  TypeScript version with BigInt.
- **Inventing constants.** Most choices of `a` and `c` are poor. Take constants from
  published tables.

## In practice

Linear congruential generators are everywhere because they are small and fast.
`java.util.Random` is one, with a 48-bit state, and it returns only the high bits for the
reason given above. `std::minstd_rand` in C++ is one with a prime modulus and no increment.
Many implementations of C's `rand` are too.

Newer designs keep the idea and repair the output. PCG runs a linear congruential
generator and scrambles each number before returning it. Python's `random` module uses the
Mersenne Twister, a different family with a far longer period. None of these is safe for
secrets.
