## The idea

The task: among all runs of `k` consecutive values, find the one with the largest sum.

Neighbouring windows overlap almost entirely. So instead of adding up each window from
scratch, slide it one step: add the value that **enters** on the right and subtract the value
that **leaves** on the left.

The bright bars are the window. Each step reads two bars, the one entering and the one
leaving, and updates `sum`. `best` remembers the largest sum so far and the pointer `best`
marks where that window starts. At the end the window jumps back there and its bars turn
orange.

## Why it works

After every slide two statements hold:

- `sum` is the total of the bars now in the window;
- `best` is the largest total among all the windows visited so far.

The first is kept true by the update: the new window is the old one without its leftmost
value and with one more on the right. The second is kept true by comparing `sum` with `best`
after each slide. Every window is visited exactly once, so at the end `best` is the answer.

## Cost

The first window takes `k` reads and each of the other `n - k` windows takes two:
`2n - k` reads in all, whatever `k` is. Adding up every window separately takes
`k(n - k + 1)` reads. For 14 values and a window of 4 that is 24 against 44, and the gap
widens as `k` grows.

## Pitfalls

- **Starting `best` at zero.** If every value is negative, so is the answer. Start from the
  sum of the first window.
- **A window that does not fit.** If `k` is zero or larger than the array there is no window
  at all. This implementation requires `1 <= k <= n`.
- **Ties.** Several windows can share the best sum. Comparing with `>` keeps the first one.
- **Floating-point values.** Adding and subtracting thousands of times lets rounding errors
  build up in `sum`. Integers do not have this problem.

## In practice

Moving averages work this way, and so does counting events in "the last 60 seconds" for a
rate limiter. The Rabin-Karp string search slides a hash instead of a sum: remove one
character's contribution, add the next.

The trick needs an operation that can be undone, as subtraction undoes addition. The
*maximum* of a window cannot be updated this way; that takes a queue that remembers the
candidates in order.
