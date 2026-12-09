## The idea

Given a row of numbers, some of them negative, find the contiguous run with the largest sum.
Think of daily gains and losses: over which stretch of days did the total rise the most?

There are n(n + 1)/2 runs, so checking each one takes quadratic time. Kadane's algorithm
needs a single pass.

Walk from left to right with the pointer `i`, keeping one number, the **current sum**: the
largest sum of any run that ends exactly at `i`. On moving to the next value there are only
two candidates for the new run. Either extend the old run by this value, or drop the old run
and start again here. Extending is better unless the old run's sum is negative. The `start`
pointer shows where the current run begins; it jumps forward each time the old run is
dropped.

Separately, remember the largest current sum seen so far and the run that produced it. That
is the **best window**: its bars are bright, and everything outside it is dimmed.

## Why it works

Writing `current(i)` for the largest sum of a run ending at `i`:

`current(i) = a[i] + max(0, current(i − 1))`, and the answer is the largest `current(i)`.

A run that ends at `i` is either `a[i]` alone, or `a[i]` attached to a run that ends at
`i − 1`. In the second case its sum is `a[i]` plus the sum of that earlier run, so the best
earlier run to attach is the best one ending at `i − 1`, and attaching it only helps if its
sum is not negative.

Every run ends somewhere. So the best run of all is the best of the best runs ending at each
position, and the pass has looked at every one of those.

This is dynamic programming with a table of `n` entries of which only the latest is ever read
again, so the table shrinks to one variable.

## Cost

One read and a constant amount of work per value: **O(n)** time and **O(1)** space. Nothing
can be faster, since every value has to be looked at.

## Pitfalls

- **All values negative.** The answer is the largest single value. Starting the best sum at
  0 instead of at the first value reports 0, the sum of an empty run. Choose the
  **All negative** input.
- **Restarting too eagerly.** The run is dropped when its sum falls below zero, not when one
  negative value appears. Choose **A deep dip forces a fresh start**: the dip of −3 is worth
  crossing, the dip of −9 is not.
- **Reporting only the sum.** To return the run itself, the start has to be remembered at
  each restart and copied when a new best is found.
- **Ties.** Several runs can share the largest sum. This version keeps the first one it
  finds.

## In practice

The largest gain between buying and selling a share is the maximum subarray of its daily
price changes. In sequence analysis the same pass finds the highest-scoring segment of a DNA
or protein sequence. The two-dimensional version, the brightest rectangle in an image, fixes
a pair of rows, adds up the columns between them, and runs Kadane's algorithm on the result.
