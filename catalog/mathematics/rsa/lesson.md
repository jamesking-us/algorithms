## The idea

RSA is a pair of operations that undo each other, where one of them can be made public
without giving the other away. Both are the same calculation: raise a number to a power
and keep the remainder after dividing by `n`. Only the exponent differs. Encrypting
raises the message to the public exponent `e`; decrypting raises the result to the
private exponent `d`, and the message comes back.

**Making the key.** The table `key` fills from left to right.

1. Take two different primes `p` and `q`, and multiply them: `n = p·q`.
2. Compute `φ = (p − 1)(q − 1)`. This counts the numbers below `n` that share no factor
   with it, and it is what makes the exponents fit together.
3. Choose `e`. It must share no factor with `φ`, or it would have no inverse. If it does,
   the next odd number is tried.
4. Find `d` with `e·d` leaving 1 when divided by `φ`. The table `euclid` does this with the
   extended Euclidean algorithm: column `r` holds the remainders of Euclid's algorithm on
   `φ` and `e`, and column `y` keeps track of how each remainder is made from `e`. Every
   row satisfies `r ≡ e·y` modulo `φ`. The row with remainder 1 therefore says
   `1 ≡ e·y`, and `y`, with `φ` added if it is negative, is `d`.

The cells `n` and `e` turn green: they are the public key. `d` turns orange and is kept
secret. `p`, `q` and `φ` are not needed any more, and must not be published either,
because anyone who has them can repeat step 4.

**Using the key.** Each exponentiation adds a table with the bits of its exponent, the
most significant on the left; the column headed `k` is the bit worth 2ᵏ. The bits are read
from the right. `square` holds the base raised to 1, 2, 4, 8 and so on, squared once per
bit. Where a bit is 1, `result` is multiplied by `square` and the bit turns orange. Every
product is reduced modulo `n` at once, so no number ever exceeds `n`. This is fast
exponentiation, the topic of its own lesson.

In **p = 61, q = 53: encrypt and decrypt 65**, the key is `n = 3233`, `e = 17` and
`d = 2753`. The message 65 becomes 2790, and 2790 to the power 2753, modulo 3233, is 65
again.

## Why it works

Euler's theorem says that if `m` shares no factor with `n`, then `m` to the power `φ`
leaves 1 when divided by `n`. Since `e·d = 1 + k·φ` for some whole number `k`,

`(mᵉ)ᵈ = m^(e·d) = m · (m^φ)ᵏ ≡ m · 1ᵏ = m` (mod n).

Decrypting gives back the message, and since `m` is below `n` it gives back exactly `m`. A
message that is a multiple of `p` or of `q` is covered as well: the same reasoning applied
modulo `p` and modulo `q` separately (Fermat's little theorem) shows that both remainders
come back, and a number below `n` is fixed by its remainders modulo `p` and `q`.

A signature runs the same two steps in the other order. **Sign with d, check with e**
raises the number 123456 to the private exponent, giving 1799891. Anyone can raise
1799891 to the public exponent and get 123456 back, but making a number that does this
needs `d`.

Why `d` stays secret: computing it needs `φ`, and computing `φ` from `n` is as hard as
finding `p` and `q`. For `n = 3233` that takes a moment by hand. For a 2048-bit `n` no
known method finishes.

**e = 3 shares a factor with φ: try 5, then 7** uses `p = 31` and `q = 41`. There
`φ = 1200 = 2⁴ · 3 · 5²`, so neither 3 nor 5 has an inverse, and the key is made with
`e = 7` and `d = 343`. Indeed 7 × 343 = 2401 = 2 × 1200 + 1.

## Cost

Write `k` for the number of bits of `n`.

| Step | Work |
|---|---|
| Euclid's algorithm for `d` | O(k) divisions |
| One exponentiation | at most 2 multiplications modulo `n` per bit of the exponent |
| One multiplication of `k`-bit numbers | O(k²) by the school method |

So encryption with a small `e` costs O(k²), and decryption or signing, whose exponent `d`
is as long as `n`, costs O(k³). Making the key in practice is dominated by something not
shown here: finding two large random primes, with a test such as Miller-Rabin.

| Input | n | Bits of d | Multiplications with d | Divisions for d |
|---|---|---|---|---|
| **p = 61, q = 53: encrypt and decrypt 65** | 3233 | 12 | 11 + 5 | 4 |
| **Sign with d, check with e** | 2021027 | 21 | 20 + 11 | 14 |
| **n above two billion: a 31-bit d** | 2113756357 | 31 | 30 + 15 | 12 |

The last two use `e = 65537 = 2¹⁶ + 1`, the exponent almost every real key uses. Its bits
are a 1, fifteen 0s and a 1, so checking a signature or encrypting takes 16 squarings and
only two multiplications.

## Pitfalls

- **Overflow.** Two numbers below `n` have a product close to `n²`. With `n` below 2³¹,
  the C, C++, C#, Go, Java and Rust versions keep `result` and `square` in 64-bit variables;
  a TypeScript number is a double, exact only to 2⁵³, so that version multiplies with BigInt. Real keys
  need arbitrary-precision arithmetic.
- **A negative `d`.** The extended Euclidean algorithm can end with a negative `y`, as it
  does in the textbook example (−367). Adding `φ` gives the same exponent in the usual
  range. Taking `y % φ` works in Python but not in C, C++, C#, Go, Java, Rust or TypeScript,
  where the remainder keeps the sign of `y`.
- **An `e` with no inverse.** If `e` shares a factor with `φ`, the remainder column never
  reaches 1. The check must come before Euclid, as it does here.
- **Textbook RSA is not secure.** The same message always encrypts to the same number, so
  an eavesdropper can test guesses. A small message with a small `e` may not wrap around
  `n` at all, and then an ordinary root recovers it. Real systems pad the message with
  random bytes first (OAEP), and sign a hash of the message with a padding scheme (PSS),
  never the raw message.
- **Primes that are too close, too small or reused.** If `p` and `q` are close together,
  `n` is easy to factor. Two keys that share a prime are both broken by one greatest
  common divisor.

## In practice

RSA, published by Rivest, Shamir and Adleman in 1977, was the first practical public-key
system and is still common for signatures and certificates, with `n` of 2048 to 4096 bits.
For new designs elliptic-curve methods are often preferred, because they give the same
security with much shorter keys.

Real implementations differ from this one in several ways. They compute `d` modulo
`lcm(p − 1, q − 1)`, which gives a smaller exponent that works just as well. They decrypt
with the Chinese remainder theorem: two exponentiations modulo `p` and `q`, each with
numbers half as long, which is about four times faster. And they take care that the time
an exponentiation takes does not depend on the bits of `d`, since timing differences have
been used to recover private keys.
