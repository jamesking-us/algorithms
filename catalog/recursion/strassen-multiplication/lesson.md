## The idea

To multiply two n by n matrices the schoolbook way, you take every row of A with every
column of B: n³ multiplications of numbers. Cut each matrix into four quarters and the same
rule, applied to the quarters, needs eight products of half-size matrices. Doing those
eight recursively gives n³ again, so nothing is gained.

In 1969 Volker Strassen found that **seven** products are enough. Each one multiplies a sum
or difference of quarters of A by a sum or difference of quarters of B:

| Product | is |
| --- | --- |
| M1 | (A11 + A22) × (B11 + B22) |
| M2 | (A21 + A22) × B11 |
| M3 | A11 × (B12 − B22) |
| M4 | A22 × (B21 − B11) |
| M5 | (A11 + A12) × B22 |
| M6 | (A21 − A11) × (B11 + B12) |
| M7 | (A12 − A22) × (B21 + B22) |

The quarters of the result come from these by adding and subtracting only:
C11 = M1 + M4 − M5 + M7, C12 = M3 + M5, C21 = M2 + M4 and C22 = M1 − M2 + M3 + M6.

Each of the seven products is a multiplication of two smaller matrices, so the method
calls itself. At size 1 it multiplies two numbers.

On screen there are three tables: reading down the columns from the left they are A, B
and the result C, which stays empty until the end. The tree shows the calls. Its root is
the whole product, each node below is one of a call's seven products and carries its name,
and a leaf is a multiplication of two numbers with the answer beside it. The line under the
picture gives the formula before each product starts, and the call stack shows the two
numbers a leaf multiplies. `multiplications` counts the leaves, and
`schoolbook multiplications` is n³ for comparison.

In **2 by 2: seven multiplications instead of eight** the quarters are single numbers.
M1 is (1 + 4) × (5 + 8) = 65 and M7 is (2 − 4) × (7 + 8) = −30, and the top left of the
result is 65 + 8 − 24 − 30 = 19, which is 1 × 5 + 2 × 7. The count stops at 7 where the
schoolbook method needs 8.

In the larger inputs a tree with every call would be too wide to read: 49 leaves for 4 by
4. So only the first product of a call, M1, is drawn with the calls below it. The other six
are single nodes: they do the same work, and `multiplications` jumps by 7, or by 49, as
each finishes. **4 by 4: 49 instead of 64** ends at 49 and **8 by 8: 343 instead of 512**
at 343.

## Why it works

Multiply the products out. C12 should be A11·B12 + A12·B22, and

M3 + M5 = A11·B12 − A11·B22 + A11·B22 + A12·B22 = A11·B12 + A12·B22.

The unwanted term A11·B22 appears once with each sign and cancels. The other three
quarters work the same way with more terms: M1 alone contributes four, and the other
products are chosen to remove the two that do not belong.

**4 by 4 times the identity** makes the cancelling easy to follow. With B the identity,
B11 and B22 are identities and B12 and B21 are zero, so M1 is 2 × (A11 + A22), M4 is −A22,
M5 is A11 + A12 and M7 is A12 − A22. Their combination M1 + M4 − M5 + M7 is A11 and nothing
else, and C comes out equal to A. Strassen's method does not notice that B is special: it
still makes 49 multiplications.

One detail makes the recursion legal. In every product the part from A is on the left and
the part from B on the right, and the checks above never swap two factors. That matters
because the quarters are matrices, and for matrices X·Y and Y·X differ.

## Cost

A call on size n makes 7 calls on size n/2 and a fixed number of additions of quarters, 18
in this form. So the number of multiplications of numbers is 7 for each halving: 7, 49,
343, and in general n^(log₂ 7) ≈ n^2.807, against n³ = n^(log₂ 8). The additions cost
O(n²) per call and do not change the exponent. The running time is **O(n^2.807)**.

The saving grows slowly. At n = 8 it is 343 against 512, a third fewer. At n = 1024 it is
about 282 million against 1074 million.

But the additions are not free. Taken all the way down to single numbers, the 1024 by 1024
product needs those 282 million multiplications and about 1.7 billion additions: 2.0
billion operations, where the schoolbook method uses 2.1 billion. At size 2 the trade is
7 multiplications and 18 additions for 8 and 4, which is a loss. This is why real
implementations stop early. Below a **crossover size** they switch to the schoolbook
loops, which also use the processor's cache and vector instructions far better. Stopping
at 64 by 64 brings the same product down to about 1.3 billion operations. Measured
crossovers range from a few dozen rows to several hundred, and against a tuned library
routine they are higher still.

Memory is O(n²): the sums, differences and products of quarters are all temporary
matrices, and a careless implementation allocates many of them at every level.

## Pitfalls

- **Recursing down to 1 by 1.** It is the clearest way to show the method, and the slowest
  way to run it. Use a crossover.
- **Sizes that are not powers of two.** Padding with zeros up to the next power of two can
  nearly double n, and that multiplies the work by almost 7. Pad only until the size
  halves evenly down to the crossover, or peel off the odd row and column.
- **Swapping factors.** (A21 + A22) × B11 is not B11 × (A21 + A22). The formulas are easy to
  mistype, and a wrong sign still gives plausible numbers: test against the triple loop.
- **Rounding.** With floating-point numbers the extra subtractions cancel large values
  against each other, as in the identity example, and the rounding error has a weaker
  bound than the schoolbook method's. It is usually acceptable, but not where each entry
  must be accurate relative to its own size.
- **Overflow.** Intermediate sums are larger than the entries of the answer. With fixed-size
  integers the products M1 to M7 can overflow when the result itself would fit.

## In practice

Strassen's method earns its place where the matrices are large and dense and the entries
are exact: integers, fractions, or numbers modulo a prime. Computer algebra libraries such
as FLINT and LinBox use it, usually in Winograd's form, which needs 15 additions per call
instead of 18. Because matrix inversion, determinants and solving systems can all be
reduced to multiplication, they inherit the same exponent.

For floating-point work the standard libraries mostly stay with the schoolbook method,
carefully blocked for the cache and run on many cores. It is predictable, accurate and hard
to beat until matrices have thousands of rows.

The historical point is larger than the practical one. Before 1969 it was widely assumed
that n³ could not be improved. Strassen's seven products showed that it could, and later
methods have pushed the exponent below 2.38. Their hidden constants are so large that none
of them is used to multiply real matrices.

The same idea, one dimension down, is Karatsuba multiplication: three half-length products
instead of four for long numbers, where this is seven instead of eight for matrices.
