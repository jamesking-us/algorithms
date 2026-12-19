## The idea

A double holds 53 significant bits. When a small number is added to a large one, the low bits of the
small one that fall below the large one's last bit are rounded away. One such loss is tiny, but a long
sum repeats it at every step, and the losses can pile up into an error far larger than a single
rounding.

**Kahan summation** (1965) keeps a second variable, the **compensation** c, that holds minus what the
last addition lost, and feeds it back into the next one:

    y = x - c          the next term, corrected by what was lost last time
    s = total + y      big + small: the low bits of y are lost here
    c = (s - total) - y    what was really added, minus what we meant to add
    total = s

The trick is the third line. In exact arithmetic it would be 0; in floating point, (s − total) is
computed exactly (for the usual cases) and recovers the part of y that made it into s, so subtracting y
leaves exactly the part that was lost, with its sign flipped.

To make every error visible as a whole number, the terms on screen are whole numbers, so every sum the
doubles produce is a whole number too and the exact sum can be computed with 64-bit integers. Up to
2^53 doubles are 1 apart; between 2^53 and 2^54 they are 2 apart, then 4, and so on. The `running error`
chart shows, after each term, how far three running sums are from the exact running sum: plain
left-to-right addition (**naive**), the same terms sorted by size with the smallest first, and Kahan's.
It also shows the compensation, negated so that it is drawn with the sign of the error it is holding
back. The `results` table gives each method's final error, adds pairwise summation (split the list in
halves, sum each half, add the two), and shows the error of the **nearest double** to the exact sum: no
method that returns a double can do better than that. The exact sum itself, 16 to 18 digits long, is in the
variable `exact sum`.

Everything here is real floating-point arithmetic. The only artificial thing is the choice of terms:
large whole numbers make the rounding steps whole and easy to read, where real data would have
fractions and the same effect in the last digits.

## Why it works

Each addition is exact up to one rounding error, and Kahan's c captures that error exactly, so the
running total plus c is (almost) the exact sum of the terms so far. The error that remains comes only
from the compensation itself being added with rounding. The standard bound is that the final error is
at most about 2ε times the sum of the **sizes** of the terms, |x1| + |x2| + ..., where ε = 2^-53, plus a
term in n ε² that is negligible in practice. For naive summation the bound grows with n: about n ε times
the same sum of sizes.

In **One large term and thirty ones: naive addition loses them all** the first term is 2^53, where
doubles are 2 apart, so each 1 added to it is a tie that rounds back down, and the naive sum ends 30
short. Adding the smallest first lets the ones accumulate to 30 before meeting the large term, and
pairwise summation adds most of the ones to each other first; both are exact. Kahan carries each lost 1
in c and gets it back on the next step, as the compensation line shows.

In **Thirty terms of similar size: rounding errors pile up** every term is a little above 2^52 and odd,
so the sum soon passes 2^53, 2^54 and beyond, and each addition rounds a little. Naive and pairwise end
12 too high. The exact sum falls between two doubles, the nearer of which is 4 too low, and Kahan, like
smallest-first here, returns exactly that double.

In **Large terms that cancel: Kahan's compensation goes wrong** the terms are 2^53, 1, −2^53, 1, repeated
six times, and the exact sum is 12. The running total swings between 2^53 and almost nothing. When it
drops back to near 0, the compensation built up while it was large is itself a rounded number, and
correcting with it adds error instead of removing it: Kahan ends 3 too high, naive 11 too low. That is
within Kahan's promise, which is about the sum of the sizes, here about 10^17, not about the sum, 12.
Sorting by size happens to be exact here: the twelve ones are added first, and the large terms then
cancel in pairs.

## Cost

Kahan summation does four floating-point operations per term instead of one, and keeps one extra
variable. It is still a single pass in O(n) time and O(1) space, and it streams: terms can arrive one at
a time. Pairwise summation is also O(n) and needs only O(log n) stack, with an error bound that grows
like log n rather than n. Sorting first costs O(n log n) and needs all the terms at once.

## Pitfalls

- **Compilers that "simplify" it.** (s − total) − y is 0 in algebra, so a compiler allowed to reorder
  floating-point arithmetic (fast-math options) may delete the compensation. Kahan summation needs
  strict IEEE semantics; the C++ build here turns off even fused multiply-add contraction.
- **Cancellation.** As the third input shows, plain Kahan can lose when a term is larger than the
  running total. **Neumaier's variant** (Kahan–Babuška) compares the two and compensates for whichever
  is smaller; on that input it returns exactly 12.
- **Sorting is not a cure.** Adding the smallest first helps when all terms have one sign, but with mixed
  signs it can still lose badly; it worked on the third input by luck of the order.
- **Exactness costs more.** When the exact rounded sum is required, there are algorithms that track every
  lost bit (Shewchuk's, used by Python's math.fsum). Kahan is cheaper but only approximately correct.

## In practice

Compensated summation appears wherever long sums of doubles must be trustworthy: numerical libraries'
sum and dot-product routines (NumPy uses pairwise summation, Julia's sum is pairwise, and many
libraries offer a Kahan or Neumaier option), accumulating statistics over large data, physics
simulations that add small time steps to a large clock, and financial totals computed in floating point.
On GPUs the same problem appears with 16-bit and 32-bit floats, where it is far worse, and is handled with
wider accumulators or pairwise reductions.
