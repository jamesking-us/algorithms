## The idea

Bubble sort only ever walks left to right, so a large value races to the end in one pass while
a small value creeps left one position per pass. Cocktail shaker sort fixes the imbalance by
turning round at each end. A pass to the right carries the largest unsorted value to the end;
the pass back to the left carries the smallest one to the front.

On screen the range `unsorted` shrinks from both sides: the right end turns green after a
pass to the right, the left end after a pass to the left. The variable `passes` counts the
passes. As in bubble sort, a pass that makes no swap means every neighbouring pair is in
order, and the sort stops.

## Why it works

A pass to the right over `a[start..end]` leaves the largest of those values at `end`: the
largest value seen so far is always the one being carried along. A pass to the left leaves
the smallest at `start`, for the same reason. So after every pass the green part at both ends
holds values in their final places, and `start..end` holds everything else.

Each swap exchanges two neighbours that are out of order, which removes exactly one
inversion (a pair of values in the wrong order). The number of swaps is therefore the number
of inversions, exactly as in bubble sort; only the comparisons and passes change.

## Cost

| Input | Comparisons | Swaps | Passes | Bubble sort |
|---|---|---|---|---|
| **Already sorted** | 11 | 0 | 1 | 11 comparisons |
| **Nearly sorted, smallest value last** | 30 | 11 | 3 | 66 comparisons, 11 passes |
| **Random, 12 values** | 51 | 32 | 6 | 66 comparisons |
| **Reversed** | 66 | 66 | 11 | 66 comparisons |

Choose **Nearly sorted, smallest value last**. The 5 at the end is a *turtle*: bubble sort
needs eleven passes to bring it home, one step each. Here the first pass to the right finds
nothing to do except one swap at the end, the first pass to the left carries the 5 all the
way to position 0, and a third pass confirms that the rest is in order.

The worst case does not improve. **Reversed** has `n(n-1)/2` inversions and each swap removes
one, so it costs 66 swaps whichever direction the passes go. The best case stays at `n-1`
comparisons. On **Random, 12 values** it saves 15 of bubble sort's 66 comparisons; on random
input in general it is less than twice as fast as bubble sort, and still `O(n²)`.

## Pitfalls

- **Forgetting to shrink the left end.** The backward pass places the smallest value; if
  `start` never moves, every later pass compares it again.
- **Checking the bounds once per round trip.** After the pass to the right the unsorted
  range may be down to one value. The code checks `start == end` before turning round, so
  it never runs an empty pass back.
- **Swapping equal neighbours.** Swap only when the right value is strictly smaller,
  otherwise equal values change their order and the sort is no longer stable.

## In practice

Cocktail shaker sort (also called bidirectional bubble sort or shaker sort) is still a
quadratic sort and is used for teaching. It shows a lesson that recurs: an algorithm can
be slow for one specific, recognisable reason, here values that have to travel left. Comb
sort attacks the same turtles by comparing values far apart, and insertion sort avoids the
problem altogether by moving each value as far as it needs to go in one sweep.
