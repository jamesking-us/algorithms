## The idea

Fibonacci search is binary search with a different cut. Instead of probing the middle of the
range, it keeps the length of the range at a **Fibonacci number** `fib` and probes `fib2`
places into it, where `fib = fib1 + fib2` are three consecutive Fibonacci numbers. What is left
after the probe is `fib1` long on the right or `fib2` long on the left: again a Fibonacci
number, so the same cut works on the next step.

Watch the three numbers in the Variables panel. They start at the smallest Fibonacci number
that covers the array (21, 13 and 8 for these 21 bars). Keeping the right part steps all
three down by one place in the sequence; keeping the left part steps them down by two. The
bright range is what can still hold the target, and `offset` marks the last element known to
be smaller.

## Why it works

The statement that stays true is: **if the target is in the array, it lies after `offset` and
at most `fib` places after it.** At the start `offset` is -1 and `fib` is at least `n`, so the
whole array qualifies.

A probe at `offset + fib2` splits that stretch. If the value there is smaller than the target,
everything up to the probe is smaller, so the probe becomes the new `offset`, and what remains
is the last `fib - fib2 = fib1` places. If it is larger, the target must come before the probe,
within `fib2` places of `offset`. Either way the statement holds with a smaller Fibonacci
number. Moving down the sequence needs only subtraction: `fib1 - fib2` is the number before
`fib2`.

The loop stops when `fib` is 1. At most one element is then left, just after `offset`, and one
last comparison settles it.

## Cost

Each step shrinks the range by a factor of about the golden ratio φ ≈ 1.618 rather than 2, so
the worst case is about `log_φ n ≈ 1.44 log₂ n` probes, against `log₂ n` for binary search. On
these 21 bars, **Last element** takes 7 probes and **First element** takes 3; binary search
needs at most 5.

| Operation | Per step |
|---|---|
| Binary search | an addition and a division by 2 |
| Fibonacci search | additions and subtractions only |

## Pitfalls

- **The probe can fall past the end.** `fib` is usually larger than `n`, so the probe is
  clamped with `min(offset + fib2, n - 1)`. Without it, the search reads beyond the array.
- **Forgetting the last element.** When the loop ends there may still be one candidate after
  `offset`. It happens when `n` is itself a Fibonacci number, as here with 21: **Last element**
  is found only by that final check.
- **Stepping the three numbers in the wrong order.** Each update must keep
  `fib = fib1 + fib2`; compute the new `fib` first and derive the others from it.
- **Expecting it to beat binary search.** In the worst case it makes more comparisons, not fewer.

## In practice

Fibonacci search was devised for machines and media where division was slow or where a probe
close to the previous one was cheaper, such as tape. Neither matters for an array in memory
today, and libraries use binary search. Its living relative is **golden-section search**, which
uses the same ratio to find the minimum of a unimodal function: there the cut is reused from
one step to the next, so each step needs only one new evaluation of the function.
