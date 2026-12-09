## The idea

How alike are two documents? One standard answer cuts each into **shingles**, its runs of k
consecutive characters ("the cat sat" has the 3-shingles `the`, `he `, `e c`, ` ca`, …), and
compares the two sets with the **Jaccard similarity**: the number of shingles they share
divided by the number in either.

Computing that directly means keeping every shingle of every document, and comparing a new
document with a million old ones means a million set intersections. **MinHash** replaces each
document with a short **signature**, a handful of numbers, from which the similarity of any
two documents can be estimated by comparing the numbers position by position.

Take a hash function h. Hash every shingle of the document and keep only the **smallest**
value: that is the document's MinHash for h. Do this for k different hash functions and the k
minimums are the signature, one column of the table on screen.

On screen each document is a row of characters, and the highlighted range is the shingle
being hashed. The variables panel lists its k hash values, and each cell of its column keeps
the smallest value seen so far in that row: a cell changes only when a smaller value comes
along. Once every column is filled, pairs of columns are compared row by row, and the cells
are marked **agree** or **differ**. The fraction of rows that agree is the estimate.

## Why it works

Think of a hash function as a random ordering of all possible shingles. Look at the shingles
in the union of the two sets, and at the one that comes first in that ordering. The two
documents have the same minimum exactly when that first shingle is in *both* sets. Every
shingle of the union is equally likely to come first, so

**Pr[min h(A) = min h(B)] = |A ∩ B| / |A ∪ B|**,

the Jaccard similarity itself. Each row of the signature is one coin flip with that
probability, and the fraction of agreeing rows is an unbiased estimate of it.

In **Three short sentences**, "the cat sat" and "the cat ran" share 6 of their 12 distinct
shingles, and their signatures agree in 2 of 4 rows: 50% both ways. "a dog ran" shares no
shingle with "the cat sat" and agrees in no row. It shares 2 of 14 with "the cat ran" (` ra`
and `ran`), and agrees in none of 4 rows: a true 14% is easy to miss with so few rows.

## Cost

| | Time | Space |
|---|---|---|
| Signing a document of m characters | O(k · m) hashes | k numbers |
| Comparing two signatures | O(k) | |

The estimate's standard error is about √(J(1 − J) / k): it shrinks only as the square root of
the number of hash functions. **Two hash functions** compares "a rose is red" with "a rose is
pink", whose true similarity is 8/15 = 53%, and the two rows happen both to differ, an
estimate of 0%. **The same pair with eight hash functions** gets 5 of 8 = 63%. A few hundred
rows bring the error down to a few percent, still far smaller than the documents.

## Pitfalls

- **Sets, not lists.** A shingle that appears twice counts once. In **banana and bandana**,
  "banana" has the 2-shingles `ba`, `an`, `na`, `an`, `na`: only three distinct ones.
  "bandana" has five distinct, and they share `ba`, `an` and `na`: a similarity of 3/5. The
  minimum ignores repeats automatically, but a direct computation must not count them.
- **Hash functions that are not independent.** If two rows always agree together, they are
  one row counted twice. Here row r uses `(a·x + b) mod 1009` with a and b worked out from r
  by a fixed formula; real implementations use stronger hash families.
- **Hash collisions.** With only 1009 possible values, two different shingles may hash alike
  and make documents look more similar than they are. Real implementations use 32- or 64-bit
  hashes.
- **The shingle size.** Too small and every document shares most shingles (all English text
  shares its letter pairs); too large and near-copies share almost none.

## In practice

MinHash was devised by Andrei Broder in 1997 to find near-duplicate web pages for AltaVista,
and it is still the standard tool for deduplicating large text collections, including the
training data of language models. Signatures are usually combined with **locality-sensitive
hashing**: rows are grouped into bands, and documents whose signatures agree on a whole band
become candidate pairs, so that similar documents are found without comparing every pair.
Libraries include `datasketch` in Python, and search engines such as Elasticsearch offer
MinHash token filters.
