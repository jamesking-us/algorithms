## The idea

**Secret sharing** splits a secret into n **shares** so that any k of them together rebuild it, while
any k − 1 of them reveal nothing at all. Shamir's scheme (1979) does it with one fact about polynomials:
k points determine exactly one polynomial of degree below k, and k − 1 points leave every value at any
other place equally possible.

The dealer picks a random polynomial of degree k − 1 whose constant term a0 is the secret, and gives
share x the polynomial's value at x, for x = 1 to n. On screen the `coefficients` array holds a0 (the
secret, 11), and a1 and a2 drawn at random; the `shares` table's first row is what was dealt. All the
arithmetic is modulo a prime p, here 17, so the shares are numbers from 0 to 16 and every non-zero
number has an inverse for division.

To rebuild, the holders of k shares evaluate the one polynomial through their points at x = 0, by
**Lagrange's formula**: the secret is the sum over the shares j of y_j times the product, over the other
shares m, of (0 − x_m) / (x_j − x_m). The `interpolation` table shows one row per share used: its x and
y, the numerator and denominator of that product, the inverse of the denominator modulo 17 (found by the
extended Euclidean algorithm), and the share's term. The terms add up to the secret.

The dealer also publishes a **check value**, a 16-bit fingerprint of the secret (FNV-1a), so that the
holders can tell whether what they rebuilt is right.

What is real and what is a stand-in: the polynomial, the shares and the interpolation are the real
scheme. The prime is tiny so that every number fits on screen; real deployments use a prime of 128 bits
or more, or work byte by byte in the field of 256 elements. The check value is a teaching stand-in and
is **not secure** here: with only 17 possible secrets anyone can fingerprint all of them and read the
secret off the published value. Real systems verify shares with verifiable secret sharing (Feldman or
Pedersen commitments) or authenticate a long, random secret.

## Why it works

**Any k shares suffice.** Two different polynomials of degree below k can agree on at most k − 1
points, because their difference has degree below k and so at most k − 1 roots, and in a field a
non-zero polynomial has no more roots than its degree. So k shares pin down the polynomial, and
Lagrange's formula is just a way of writing it down: each product is 1 at its own x_j and 0 at every
other share, so the sum takes the right value at every share.

In **Three of five shares rebuild the secret** shares 1, 3 and 5 are used. For share 1 the numerator is
(0 − 3)(0 − 5) = 15, the denominator (1 − 3)(1 − 5) = 8, whose inverse modulo 17 is 15 (since 8 × 15 =
120 = 7 × 17 + 1), and the term is 15 × 15 × 15 = 9 modulo 17. The three terms 9, 12 and 7 add to 28,
which is 11 modulo 17: the secret, and its fingerprint matches.

**Any k − 1 shares say nothing.** For every candidate secret s, adding the point (0, s) to the k − 1
shares gives k points, and exactly one polynomial passes through them. Since the dealer's other
coefficients were uniformly random, every one of those polynomials was equally likely to be the one
dealt, so every secret is equally likely given the shares. In **Two shares fit every possible secret**
the array tries all 17 guesses: each one fits shares 2 and 4 perfectly, and each implies a different
value for share 1, the share nobody has shown. Nothing about the secret can be learned without a third
share.

**A wrong share goes unnoticed by the arithmetic.** In **A corrupted share rebuilds the wrong secret,
and the check value notices** share 2 arrives as 9 instead of 7 (marked in the `received` row).
Interpolation happily fits a different polynomial and returns 7. Only the check value, a3f6 instead of
the published 2bd7, shows that something is wrong, and it cannot say which share it was.

## Cost

Dealing evaluates the polynomial at n points by Horner's rule, O(n k) multiplications. Rebuilding with
Lagrange's formula at one point costs O(k²) multiplications and k inverses, each O(log p) by the
extended Euclidean algorithm. Each share is as large as the secret, so the total storage is n times
the secret's size.

## Pitfalls

- **The check value here leaks the secret.** A 16-bit hash of a number below 17 can be inverted by
  trying all 17; it is shown only to make corruption visible. Never publish an unsalted hash of a short
  secret.
- **Arithmetic must be in a field.** Doing the scheme with ordinary integers leaks information: the
  size and parity of the shares narrow down the secret. Everything has to be reduced modulo a prime (or
  done in another finite field), and x = 0 must never be handed out as a share.
- **Coefficients must be uniformly random and fresh.** Reusing them, or drawing them from a weak
  generator, breaks the "k − 1 shares say nothing" argument. The shared generator used on this site is
  for reproducible demonstrations only and is not a cryptographic generator.
- **No integrity by itself.** A single dishonest holder can make the group rebuild any value they like.
  Detecting that needs verifiable secret sharing; locating the bad share needs extra shares and
  error correction, as in Reed-Solomon decoding.
- **Rebuilding exposes the secret.** Whoever combines the shares learns it; threshold cryptography
  avoids ever reassembling the key by computing with the shares directly.

## In practice

Shamir's scheme protects master keys and recovery keys: splitting a root key among several officers or
machines (key ceremonies, hardware security modules), recovery of a vault's unsealing key, and backup
schemes for wallet seeds. It is the base of threshold signatures and of secure multi-party computation,
where parties compute on shares without revealing their inputs. The mathematics is the same as in
**Lagrange interpolation** and in **Reed-Solomon code**, which adds redundancy so that wrong shares can
be found and corrected; the inverses come from **Extended Euclid**.
