## The idea

Keep the left part of the array sorted and grow it one value at a time. Take the next value
and let it sink leftwards, swapping it with its left neighbour for as long as that neighbour
is larger. This is how most people sort a hand of cards.

The bright bars, labelled `prefix`, are the part being kept in order. Each round one more bar
lights up on the right and sinks to its place.

Here the value moves by swaps so that you can follow its bar. The usual variant holds the new
value aside, shifts each larger value one place right, and writes the held value into the
gap: the same comparisons, about half the writes.

## Why it works

Before round `i`, `a[0..i-1]` is sorted. During the round the new value is at `a[j]`, and
everything in the prefix to its right is larger than it and still in order. The loop stops
when the left neighbour is not larger, or there is none, and at that moment `a[0..i]` is
sorted.

Nothing is final until the last round, because a later value may still need to go in front.
That is why the bars turn green only at the end.

## Cost

| Case | Comparisons | Swaps | When |
|---|---|---|---|
| Best | `n-1` | 0 | Already sorted |
| Average | about `n²/4` | about `n²/4` | Random order |
| Worst | `n(n-1)/2` | `n(n-1)/2` | Reversed |

Each swap removes exactly one inversion (a pair in the wrong order), and each round makes at
most one comparison that does not lead to a swap. The running time is therefore proportional
to `n` plus the number of inversions. Choose **Nearly sorted, 16 values**: four values are one
step out of place, and the sort is done after 19 comparisons and 4 swaps.

## Pitfalls

- **Testing `j > 0` too late.** Check the bound before comparing, or the first value is
  compared with something outside the array.
- **Swapping equal values.** Stop when the neighbour is equal. Moving past it reverses equal
  values, and the sort is no longer stable.
- **Large reversed or random input.** The cost is quadratic.
- **Binary search does not rescue it.** It finds the place in `O(log n)` comparisons, but the
  values still have to be shifted one by one.

## In practice

Insertion sort is the standard choice for small arrays and for input that is almost sorted.
Library sorts use it as their last step: introsort switches to it for small ranges, and
Timsort uses a binary insertion sort to build its short runs. Shellsort is insertion sort run
over values a gap apart, to move far-away values quickly.
