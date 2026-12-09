## The idea

Imagine the array as a stack of pancakes of different sizes, position 0 on top. The only move
allowed is a *flip*: slide a spatula under some pancake and turn over everything above it,
which reverses a prefix `a[0..k]`. Can you sort the stack?

Yes, one pancake at a time. Find the largest pancake in the unsorted part, the range `stack`
on screen (the pointer `largest` tracks the search). Flip it to the top, then flip the whole
unsorted stack so that it lands at the bottom, where it turns green. The stack is now one
pancake shorter. Each flip appears as the range `flip` from position 0, reversed by swapping
its two ends and moving inwards. The variable `flips` counts them.

## Why it works

After the first flip the largest value of `a[0..size-1]` is at position 0; reversing
`a[0..size-1]` then moves it to position `size-1`, its final place. Nothing beyond
`size-1` is ever touched again, because every later flip is shorter. Two flips are skipped
when they are not needed: if the largest value is already at the bottom of the stack, no flip
at all; if it is already on top, only the second.

## Cost

| Input | Flips | Comparisons | Swaps |
|---|---|---|---|
| **Already sorted** | 0 | 45 | 0 |
| **Reversed (one flip)** | 1 | 45 | 5 |
| **Random, 10 values** | 15 | 45 | 38 |
| **Two flips every time (2n-3)** | 13 | 28 | 26 |

Each of the stacks of size `n` down to 3 takes at most two flips, and the stack of size 2 at
most one, so the algorithm never makes more than `2(n-2) + 1 = 2n-3` flips. Choose **Two flips
every time** to see the bound reached: for 8 pancakes, 13 flips. **Reversed** is the other
extreme: one flip of the whole stack sorts it.

The search for the largest value costs `n(n-1)/2` comparisons whatever the input, and a flip
of `k+1` pancakes costs about `k/2` swaps, so in an array, where a flip is not a single
action, the algorithm is `O(n²)`.

## Pitfalls

- **Flipping when it is not needed.** Flipping a value that is already on top or already at
  the bottom wastes flips and breaks the `2n-3` bound.
- **Reversing the wrong range.** A flip always starts at position 0. Reversing `a[i..k]` for
  some other `i` is a different, more powerful move.
- **Counting swaps as the cost.** In the puzzle the cost is the number of flips; each flip is
  one move however many pancakes it turns.

## In practice

Pancake sorting matters where a prefix reversal really is one operation: a robot with a
spatula, or a network whose processors are connected by prefix reversals (the *pancake
graph*). In genome studies, *signed* pancakes (each with a burnt side) model how chromosomes
rearrange. Finding the fewest flips for a given stack is NP-hard. The simple method shown here
uses up to `2n-3`; William Gates and Christos Papadimitriou showed in 1979 that `(5n+5)/3`
flips always suffice, and the best bound known today is about `18n/11`.
