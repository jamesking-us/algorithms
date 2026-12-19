## The idea

Comparing two strings of length m can take m character comparisons. Comparing two numbers
takes one. So turn the pattern into a number, its **hash**, turn each stretch of m
characters of the text into a number in the same way, and compare numbers. Only where the
numbers agree are the characters themselves compared.

This pays only if the hash of the next stretch is cheap to get, and it is. Read a string
as a number written in base 256, one digit per character code, and keep the remainder
modulo a prime, here 101. When the window slides one place, its leading digit drops out
and a new last digit comes in:

`next = ((hash − leaving · 256^(m−1)) · 256 + entering) mod 101`

That is a constant amount of work whatever m is. A hash that can be updated like this is
called a **rolling hash**.

On screen the bar `window` marks the stretch of text being hashed, and the variables show
`pattern hash` and `window hash`. Each slide reads two characters: the one that leaves the
window and the one that enters. The pattern stays where it is until the two hashes are
equal. Then it moves under the window and is compared with it, tile by tile.

In **ABRA in ABRACADABRA** the pattern hashes to 21, and only the windows at positions 0
and 7 do too. Both are matches, so all eight character comparisons are ones that succeed.

## Why it works

Equal strings have equal hashes. A window whose hash differs from the pattern's therefore
cannot be an occurrence, and passing over it loses nothing.

The converse does not hold. There are only 101 possible hashes and far more possible
strings, so different strings must sometimes share one. That is why equal hashes are
followed by a real comparison: the algorithm never reports a place where the pattern does
not occur. **A spurious hit: equal hashes, different strings** has one. `BAN` hashes to 3,
and so does the window `NA` followed by a space at position 4. The first comparison, `N`
against `B`, settles it, and the counter `spurious hits` goes up.

The rolling update is exact, not an estimate. Arithmetic modulo a number can be done on
remainders: taking the remainder after every step gives the same result as computing the
whole base-256 number, which would be astronomically large, and taking the remainder once.

## Cost

| Case | Time | When |
|---|---|---|
| Expected | O(n + m) | Spurious hits are rare: about one window in p for a prime modulus p |
| Worst | O(n · m) | Every window has the pattern's hash |

Hashing the pattern and the first window costs m steps each, every slide costs a constant,
and every hit costs up to m comparisons. Memory is a handful of numbers.

**No match, and not one character compared** is the expected case at its best: 17 windows,
17 hashes, none equal to the pattern's, and the comparisons counter stays at zero. **Worst
case: every window is a match** is the other end. All eight windows are real occurrences,
each has to be verified in full, and the 24 comparisons are exactly what naive matching
needs. The hashing was pure overhead.

## Pitfalls

- **Negative remainders.** `hash − leaving · high` can be negative, and `%` then gives a
  negative result in C, C++, C#, Go, Java, Rust and TypeScript. The code adds the modulus before subtracting so
  that every operand stays non-negative.
- **Overflow.** `hash · base + entering` must fit in the integer type. With a modulus near
  2³¹ that product needs 64 bits; with a modulus near 2⁶¹ it needs 128-bit multiplication.
- **Skipping the verification.** Without it the algorithm reports spurious hits as matches.
  That is sometimes accepted, with a large modulus and a known error probability, but then
  it is a different algorithm with a different promise.
- **Recomputing the power.** `256^(m−1) mod p` is needed at every slide. Compute it once,
  as `high` is here.
- **A small or predictable modulus.** With 101, about one window in a hundred is a spurious
  hit. That is useful for this lesson and bad for speed. And if the base and modulus are
  fixed and known, an adversary can construct text in which every window collides. Real
  implementations use a large modulus and choose the base at random at start-up.

## In practice

For one pattern in ordinary text, Rabin-Karp is rarely the fastest choice: it reads every
character and does arithmetic on each, where **Boyer-Moore-Horspool** skips most of them.

Its strength is that a hash can be looked up. To search for a thousand patterns of the
same length at once, put their hashes in a hash set and slide one window: the cost per
position stays constant. Plagiarism and near-duplicate detection work this way, comparing
fingerprints of every k-character stretch of two documents. `rsync` uses a rolling
checksum to find blocks that a remote file already has, and deduplicating backup tools use
one to cut files into chunks at positions determined by content. The same hash, extended
to rows and columns, finds a small picture inside a large one, and with a binary search on
the length it finds the longest stretch that two strings share.
