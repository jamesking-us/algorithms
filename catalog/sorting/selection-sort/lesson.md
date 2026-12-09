## The idea

Scan the unsorted part for its smallest value and swap that value to the front of the
unsorted part. It is now in its final position and turns green. Repeat with what is left.

The pointer labelled `smallest` sits under the smallest value found so far in the current
scan. It jumps each time a smaller one turns up.

## Why it works

Before round `i`, the first `i` positions hold the `i` smallest values in sorted order. Round
`i` finds the smallest of the rest, which is the next value in sorted order, and puts it at
position `i`. Nothing that has turned green is ever compared or moved again.

After `n-1` rounds one value is left. It is the largest, so it is already in place.

## Cost

| | Count | When |
|---|---|---|
| Comparisons | `n(n-1)/2` | Always |
| Swaps | at most `n-1` | Always |

The scan cannot stop early: the smallest value might be the last one it looks at. Choose
**Already sorted** and count: still 66 comparisons for 12 values, the same as every other
input. Some of the swaps exchange a value with itself; skipping those saves nothing that
matters.

## Pitfalls

- **It is not stable.** The swap can carry the front value past an equal one. In `2 2 1`,
  swapping the first `2` with the `1` puts it behind the second `2`.
- **It does not benefit from order in the input.** Insertion sort finishes sorted input in
  `n-1` comparisons; selection sort does not notice.
- **Off-by-one in the scan.** The scan starts at `i+1`, and the outer loop can stop one short
  of the end.

## In practice

Its one strength is the small number of swaps: at most `n-1`, where insertion sort and bubble
sort can need `n(n-1)/2`. That matters when moving an element costs far more than comparing
two. Otherwise insertion sort is the better simple sort.

The idea scales, though. Heapsort is selection sort with a heap in place of the linear scan,
which finds each next value in `O(log n)` instead of `O(n)`.
