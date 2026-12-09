## The idea

Walk along the array comparing each value with its right-hand neighbour, and swap the two
whenever the left one is larger. One such pass carries the largest value all the way to the
end, where it turns green. Repeat on the part that is not green yet.

If a whole pass makes no swap, every neighbouring pair is in order, so the array is sorted
and the algorithm stops early.

## Why it works

Within a pass, after positions `j` and `j+1` have been compared, `a[j+1]` is the largest of
`a[0..j+1]`: the largest value seen so far is always the one being carried forward. So when
the pass ends, the largest value of the unsorted part sits at its end.

After `k` passes the last `k` positions therefore hold the `k` largest values in order, and
no later pass touches them.

## Cost

| Case | Comparisons | Swaps | When |
|---|---|---|---|
| Best | `n-1` | 0 | Already sorted: one pass, then stop |
| Average | about `n²/2` | about `n²/4` | Random order |
| Worst | `n(n-1)/2` | `n(n-1)/2` | Reversed |

Each swap removes exactly one inversion (a pair of values in the wrong order), so the number
of swaps is the number of inversions in the input.

Choose **Nearly sorted, smallest value last**. Only one value is out of place, yet the sort
needs all 11 passes and 66 comparisons, because a small value moves just one step left per
pass. A large value at the front has no such trouble: it reaches the end in a single pass.

## Pitfalls

- **Leaving out the early exit.** Without the `swapped` flag even sorted input costs
  `n(n-1)/2` comparisons.
- **Scanning the finished part again.** Each pass can stop one position earlier than the last.
- **Swapping equal neighbours.** Swap only when the left value is strictly larger. Otherwise
  equal values change their relative order and a pass over them always reports a swap.

## In practice

Bubble sort is for teaching, not for use. Insertion sort is just as short, is also stable and
in place, and does fewer comparisons on typical input. Two variants attack the slow small
values: cocktail shaker sort alternates the direction of the passes, and comb sort compares
values a shrinking gap apart, the same idea that turns insertion sort into Shellsort.
