## The idea

The direct way to raise a number to the power `e` is to multiply by it `e − 1` times. But
one multiplication can also double the exponent: squaring `b⁴` gives `b⁸`. Repeated
squaring produces `b`, `b²`, `b⁴`, `b⁸` and so on, one multiplication each.

Every exponent is a sum of powers of two. Its binary digits say which ones. For example
13 is `1101` in binary, which is 8 + 4 + 1, so `b¹³ = b⁸ × b⁴ × b¹`. Multiply together the
squares that match the 1 bits and skip the rest.

The row `bits` holds the exponent in binary, most significant bit on the left. The
algorithm reads it from the right. `square` is the base raised to the place value of the
bit being read: 1, then 2, 4, 8. If the bit is 1, `result` is multiplied by `square` and
the bit turns orange. Then `square` is squared, ready for the next bit. The bar
`bits left` covers the bits not yet read.

Every product is reduced modulo `m` straight away, so no number ever grows beyond `m`.

In **3 to the power 13, modulo 1000**, `result` starts at 1 and becomes 3, 243 and 323.
Those are 3¹, 3⁵ and 3¹³, each modulo 1000, and 3¹³ is 1594323.

## Why it works

Before each bit is read, two things are true:

- `square` is the base to the power 2ʲ, where `j` counts the bits already read;
- `result` is the base to the power given by those `j` bits alone.

A 1 bit in place `j` adds 2ʲ to the exponent, and adding to an exponent means multiplying
by that power, which is `square`. A 0 bit adds nothing. Squaring `square` moves it to the
next place. After the last bit, the bits read are the whole exponent.

Taking remainders along the way does not change the answer, because the remainder of a
product depends only on the remainders of its factors.

**A thirty-bit exponent: 2 to the power p - 1, modulo the prime p** is a check that can be
done by reasoning. Fermat's little theorem says that for a prime `p` and a base that `p`
does not divide, the answer must be 1. `result` passes through values that look like
noise, and the fifteenth and last of them is 1.

## Cost

One squaring for every bit except the last, and one more multiplication for every 1 bit.
An exponent with `k` bits therefore costs between `k` and `2k − 1` multiplications, where
`k` is about `log₂ e`.

The two middle inputs have almost the same exponent. **An exponent that is a power of two:
squaring only** is 256, a single 1 followed by eight 0s: 9 multiplications. **An exponent
of all ones: every bit multiplies** is 255, eight 1s: 15 multiplications. One at a time
they would take 255 and 254.

The thirty-bit exponent needs 44 multiplications in place of 1000000005. That difference is
the reason the algorithm exists.

For numbers that fit a machine word each multiplication takes constant time. For the
numbers of thousands of bits used in cryptography each one is expensive, which makes the
small count matter more.

## Pitfalls

- **Overflow before the remainder is taken.** Two numbers below `m` have a product close
  to `m²`. For a modulus near 2³¹ that needs 64 bits, which is why the C, C++, C#, Go, Java
  and Rust versions keep `result` and `square` in 64-bit variables and the TypeScript version
  multiplies with BigInt. A 64-bit modulus needs a
  128-bit product.
- **Leaving out the modulus.** The exact value of `3¹⁰⁰⁰` has 1585 bits. Without a modulus
  the numbers grow until the multiplications are no longer cheap.
- **A modulus of 1.** Everything is 0 modulo 1, also when the exponent is 0. The code
  starts from `1 % modulus` and not from 1 for this reason.
- **Negative exponents** need a modular inverse first. That is another algorithm, extended
  Euclid.
- **Secret exponents.** Which multiplications happen depends on the bits of the exponent,
  and timing can reveal them. Cryptographic code uses variants that do the same work for
  every bit.

## In practice

This is `pow(b, e, m)` in Python, `BigInteger.modPow` in Java and `BigInteger.ModPow` in
.NET. RSA and Diffie-Hellman are built on it, and so is the Miller-Rabin primality test.

The method needs only an operation that can be applied to its own result, in any grouping.
Squaring a matrix in place of a number gives the n-th Fibonacci number in `O(log n)` steps,
and doubling a point in place of squaring is how elliptic-curve cryptography multiplies.
