## The idea

Given a list of numbers, some of them negative, find the run of consecutive values with the
largest sum. In **The classic example** that run is 4, −1, 2, 1, with sum 6. Taking the −1
is worth it because the values on both sides make up for it.

Divide and conquer splits the array at its middle. The best run is in one of three places:
entirely in the left half, entirely in the right half, or across the middle, containing both
`a[mid]` and `a[mid + 1]`. The first two are the same problem on half the array, so they are
solved by recursion. The third is solved directly.

A run across the middle is a piece that ends at `mid` joined to a piece that starts at
`mid + 1`, and the two pieces can be chosen separately. So the search walks left from `mid`
keeping the best sum so far, then right from `mid + 1` doing the same. The `crossing` bar
grows as it finds better ends. The `subarray` bar shows the part of the array the current
call owns, and the variables show the three candidates before the call keeps the largest.
At the end the winning run is highlighted under the `best` bar.

## Why it works

Every run of the array either stops at or before `mid`, starts after `mid`, or contains both
`a[mid]` and `a[mid + 1]`. The three cases cover every run, so the largest of the three
answers is the largest overall.

For the crossing case, the sum is (sum of the left piece) plus (sum of the right piece). The
left piece can be any run ending at `mid`, the right piece any run starting at `mid + 1`, and
neither choice limits the other. Maximising each separately therefore maximises the total.
Each piece must hold at least one value: the crossing run is not allowed to be empty on
either side. That is why the first sum on each side is always taken, even when it is
negative, and why **All negative** correctly answers −2, its largest single value.

## Cost

Each call does a linear scan for the crossing run and then makes two calls on halves:
`T(n) = 2 T(n/2) + O(n)`, which is `O(n log n)`, the same recurrence as merge sort. There are
`2n − 1` calls in all: 31 for the 16 values of **Sixteen daily price changes**. The recursion
is about `log₂ n` deep.

[Kadane's algorithm](../../dynamic-programming/kadane/) does better. It scans once, keeping
the best run that ends at the current position, and finishes in `O(n)` time and `O(1)`
space. Checking every run directly takes `O(n²)`.

## Pitfalls

- **Letting a side be empty.** Starting the left and right sums at 0 and taking a side only
  when it improves gives a "crossing" run that may not cross at all, and on an all-negative
  array an answer of 0 for a run that does not exist.
- **Deciding what an empty run is worth.** Some versions of the problem allow the empty run
  and answer 0 for **All negative**. Either is fine, but the base case and the crossing scan
  must agree.
- **Ties.** Here a tie goes to the left half, then to the crossing run. Without a fixed rule,
  two implementations can report different runs with the same sum.
- **Overflow.** The sum of many large values can exceed 32 bits even when every value fits.

## In practice

For a single array, Kadane's scan is what people use. The divide and conquer version matters
because its pieces combine. If each segment stores its total, its best prefix, its best suffix
and its best run, two neighbouring segments combine in constant time. A segment tree built
this way answers "best run between positions `i` and `j`" and accepts updates, each in
`O(log n)`. The same split also parallelises well, and in two dimensions it leads to the
standard `O(n³)` method for the largest-sum rectangle. **Sixteen daily price changes** is the
textbook framing: the best run of daily changes is the best day to buy followed by the best
day to sell.
