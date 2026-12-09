## The idea

Given some positive whole numbers and a target, can some of them be chosen so that they add
up to exactly the target?

With `n` numbers there are 2ⁿ subsets to try. Instead, fill in a table of yes-or-no answers
to smaller questions.

The table has one row per number, labelled with it, under a row labelled `none`. There is
one column per sum, from 0 up to the target. A cell holds 1 if its column's sum can be made
using only the numbers in its row and the rows above, and 0 if it cannot.

The top row is known: with no numbers, only the sum 0 can be made. Every other cell is
filled from the row above:

- If the cell directly above holds 1, the sum can already be made without this number.
  Write 1.
- Otherwise, if the number is no larger than the sum, look in the row above, as many columns
  to the left as the number is large. If that smaller sum can be made, adding this number
  makes this one.

The bottom-right cell answers the question.

## Why it works

Writing `v` for the number in row `i`:

`dp[i][s] = dp[i−1][s]` or (`v ≤ s` and `dp[i−1][s − v]`),

with `dp[0][0]` true and the rest of row 0 false.

A subset of the first `i` numbers that adds up to `s` either leaves out number `i` or
includes it. If it leaves it out, it is a subset of the first `i − 1` numbers that adds up
to `s`. If it includes it, the other members are a subset of the first `i − 1` numbers that
adds up to `s − v`. Those are exactly the two cells consulted.

Reading from the row *above* keeps each number to a single use: that row knows nothing about
number `i`.

When the answer is yes, walk back from the bottom-right cell to find a subset. Where the
cell above also holds 1, the number in this row is not needed: step up (blue). Otherwise it
is part of the subset (orange): step up, and left by the number. The orange rows are the
chosen numbers.

## Cost

With `n` numbers and target `T` there are (n + 1)(T + 1) cells: **O(nT)** time and space.
One row is enough if only the yes or no is needed.

As with the knapsack, `T` is a number and not a size. A target with twice as many digits
makes the table enormously wider, and the problem is NP-complete.

## Pitfalls

- **A large target.** A target of a billion means a billion columns. With few numbers and a
  huge target, trying all 2ⁿ subsets is the better choice, or splitting the numbers into two
  halves and matching their sums.
- **The one-row version must be filled from right to left**, or a number is used more than
  once.
- **Greedy fails.** Choose the **Taking the largest first fails** input: 6 fits in 9, but
  then neither 5 nor 4 does, and the answer is 5 + 4.
- **Negative numbers** do not fit the columns directly. The sums have to be shifted so that
  the smallest reachable one sits in column 0.
- **Whether, how many, which.** The 0/1 table says whether a subset exists. Replacing "or"
  with addition counts the subsets. Finding one needs the walk back.

## In practice

Subset sum is the core of the knapsack problem and one of the simplest NP-complete problems
to state. Dividing a set into two halves of equal total is the special case where the target
is half the sum. Accountants meet it when working out which invoices a single bank payment
covers.

A fast implementation stores a row as the bits of a machine word, so that one shift and one
"or" update 64 sums at a time.
