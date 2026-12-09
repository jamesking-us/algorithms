## The idea

Multiplying two `n`-digit numbers the way it is taught at school multiplies every digit of
one by every digit of the other: `n²` single-digit products. `schoolbook multiplications`
shows that count, 16 for two four-digit numbers.

Split each number in the middle. With `x = a·10ʰ + b` and `y = c·10ʰ + d`,

`x · y = ac·10²ʰ + (ad + bc)·10ʰ + bd`.

That is four half-length products, and doing it recursively still costs `n²`. Karatsuba's
observation is that the middle term does not need two products of its own:

`ad + bc = ac + bd − (a − b)(c − d)`.

So three products are enough: `ac`, `bd` and `(a − b)(c − d)`. The rest is addition,
subtraction and shifting by powers of ten, which are cheap.

Each call is a node of the tree. A node that splits shows how many digits it works on, and
the text beside it shows the split, such as `61|74 × 25|38`. Its three children are, from
left to right, the high halves, the low halves, and the two differences. A call on two
single digits is a leaf such as `6×2`: it is multiplied directly and counted in
`multiplications`. When a call returns, the caption shows how its three results combine,
and the text beside the node becomes the product.

In **6174 × 2538** the tree has nine leaves where the school method needs sixteen products.

## Why it works

Expand `(a − b)(c − d) = ac − ad − bc + bd` and rearrange: `ad + bc = ac + bd − (a − b)(c − d)`.
Both `ac` and `bd` are needed anyway, so the middle term costs one more multiplication
instead of two.

The differences can be negative. The code multiplies their sizes and works out the sign
separately: the product is negative exactly when one difference is negative and the other is
not. That is why some captions add the third product and others subtract it. In the first
inner call, `61 × 25`, the differences are `6 − 1 = 5` and `2 − 5 = −3`, the leaf is `5×3`,
and the caption reads `(12 + 5 + 15)`.

A difference is never longer than the longer of its two halves, so all three calls work on
numbers about half as long. The recursion ends at single digits.

## Cost

Each level triples the number of calls and halves their length. After `log₂ n` levels there
are `3^(log₂ n) = n^(log₂ 3)` leaves, about **n^1.585** single-digit products instead of
`n²`. The additions and subtractions in a call take time proportional to its length and do
not change that bound.

For four digits that is 9 against 16. For eight it is at most 27 against 64, and
**Eight digits each** needs only 18, because a product with a zero operand is skipped and
some differences turn out shorter than a half. For a thousand digits it is about 57,000
against 1,000,000.

The recursion is `log₂ n` deep, and the numbers held along one path add up to **O(n)**
digits.

## Pitfalls

- **Using sums instead of differences.** The identity `ad + bc = (a + b)(c + d) − ac − bd`
  also works and needs no signs, but `a + b` can carry into one more digit, so the third
  product is no longer half-length. Differences never grow, at the price of tracking a sign.
- **Recursing all the way down.** This version stops at single digits to make the counting
  clear. In real code the bookkeeping costs more than it saves on short numbers, so
  libraries switch to the school method below a threshold of a few dozen machine words.
- **Numbers of different lengths.** In **Unequal lengths** the split is placed by the longer
  number, so the high half of 789 is zero, the first product vanishes, and the root has two
  children. When the lengths differ greatly, splitting both numbers in the middle wastes
  work; libraries cut the long number into pieces the length of the short one.
- **Splitting off-centre.** Both numbers must be split at the same position, or the three
  terms no longer line up on the same powers of ten.

## In practice

Karatsuba found the method in 1960 as a student, disproving Kolmogorov's conjecture that
`n²` could not be beaten.

Arbitrary-precision libraries use a ladder of methods. GMP, CPython's `int` and Java's
`BigInteger` all use the school method for short numbers and Karatsuba above a threshold.
GMP and Java then move on to Toom-Cook, which splits into three or more parts, and GMP to
methods based on the fast Fourier transform for very long numbers. Cryptography with keys of a few thousand bits works
in the range where Karatsuba pays.

The same trick multiplies polynomials, and Strassen's matrix multiplication applies the
idea to matrices: seven half-size products instead of eight.
