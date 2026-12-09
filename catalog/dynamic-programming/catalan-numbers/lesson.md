## The idea

In how many ways can `n` pairs of brackets be written so that they match? One pair: `()`. Two
pairs: `(())` and `()()`. Three pairs: five ways. The counts 1, 1, 2, 5, 14, 42, ... are the
**Catalan numbers** `C(n)`, and they count a surprising number of other things too.

Every non-empty matching sequence starts with `(`. Find the `)` that closes it. Between them is
a matching sequence of some `i` pairs, and after it a matching sequence of the other
`n − 1 − i` pairs:

`(` *inside* `)` *after*

Every sequence splits this way in exactly one way, and any choice of *inside* and *after*
makes a sequence. So the number of sequences whose first bracket encloses `i` pairs is
`C(i) × C(n − 1 − i)`, and `C(n)` is the sum of these over `i`.

Two tables share the stage. `catalan` is one row of answers, `C(0)` to `C(n)`. `terms` has a row
for each number of pairs and a column for each number of pairs the first bracket can enclose;
each cell holds one product of the sum. To fill row `n`, each term reads two cells of
`catalan`, both for fewer pairs, and the row's total becomes `C(n)`.

At the end the sequences for a small number of pairs are written out, built exactly as the
recurrence says, one group per term. Each group is a row of tiles named after its shape: in
`(1)1` there is one pair inside the first bracket and one after it. While a group is written,
its term's cell lights up; then it turns green. In **Up to four pairs**, the five sequences of
three pairs come out as `()()()` and `()(())` in `(0)2`, then `(())()` in `(1)1`, then
`(()())` and `((()))` in `(2)0`: 2 + 1 + 2, the row `3 pairs` of `terms`.

## Why it works

The split at the partner of the first bracket is a one-to-one correspondence between sequences
of `n` pairs and triples (`i`, a sequence of `i` pairs, a sequence of `n − 1 − i` pairs). The
partner exists and is unique because the depth returns to zero for the first time there. The
part inside is matched because it starts and ends at depth one; the part after is matched
because it starts and ends at depth zero. So

`C(0) = 1`, and `C(n) = C(0)·C(n−1) + C(1)·C(n−2) + … + C(n−1)·C(0)`.

The table holds each `C(i)` once, so each term is a lookup instead of a recursive count.

## Cost

Row `n` has `n` terms, so filling up to `n` takes 1 + 2 + … + n = **O(n²)** multiplications,
and the answers take **O(n)** space (the `terms` table, drawn here to show the recurrence,
takes O(n²)). The numbers themselves grow like 4ⁿ / n^1.5: `C(19)` is the last one that fits
in a 32-bit signed integer, and `C(35)` the last that fits in 64 bits.

There is also a closed form, `C(n) = (2n)! / ((n + 1)! n!)`, which is the binomial coefficient
C(2n, n) divided by n + 1. It is quick with big integers, but the recurrence is what explains
where the numbers come from, and the same split works for structures with no closed form.

## Pitfalls

- **Overflow.** The products grow fast. Compute the closed form with care: (2n)! overflows long
  before `C(n)` does.
- **Do not recurse without a table.** Computing `C(n)` from the recurrence by plain recursion
  recomputes the small values an exponential number of times.
- **Counting is not listing.** There are `C(n)` sequences, about 4ⁿ of them; writing them all
  out is only sensible for small `n`, which is why this topic lists at most three pairs.

## In practice

The same recurrence, with the same split into a left part and a right part, counts binary
trees with `n` nodes (the root's left subtree has `i` nodes), the ways to triangulate a polygon
with `n + 2` sides, the ways to fully parenthesize a product of `n + 1` factors (the orders that
matrix-chain multiplication chooses among), monotone lattice paths that never cross the
diagonal, and the sequences of pushes and pops that a stack can perform. Recognising a Catalan
count is often the quickest way to know how many cases a brute-force search would face.
