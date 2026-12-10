## The idea

A librarian who shelves books in order does not pack them tight. Leave a little space after
each book, and a new one can usually be slipped in without moving the rest of the shelf.
**Library sort** (also called gapped insertion sort) does the same with an array.

Insertion sort's expensive part is the shifting: to insert a value into a packed sorted
array, everything larger must move one slot right. Library sort keeps the sorted values on a
**shelf** twice as long as the input, with empty slots between them:

- **Search.** Binary search the shelf for the new value's place. The variable `search` shows
  the slots still in play. A probe that lands on an empty slot reads the next slots to its
  right until it finds a value; those reads show as `empty` in the captions.
- **Place.** If the slot at the place, or the one just before it, is empty, the value goes
  straight in. Only if both are taken does a short run of values shift one slot right, into
  the nearest gap. The variable `shifts` counts the moves.
- **Rebalance.** After 1, 2, 4, 8, ... insertions the captions say `Shelved so far`, and the
  values are spread out again, value `r` going to slot `2r + 1`, so that every value has a
  gap before it.

At the end the values are taken off the shelf, left to right, skipping the gaps.

## Why it works

Two things stay true. First, **the values on the shelf, read left to right with the gaps
skipped, are in rising order.** The search keeps the invariant that every value left of `lo`
is at most the new value and every value from `hi` on is larger; when the bounds meet, the new
value goes at that boundary (or into the gap just before it), and a shift moves a run of
values together, so their order is kept.

Second, **a rebalance never overwrites a value it has not moved yet.** Value `r` is never to
the right of slot `2r + 1`: it was there or further left after the last rebalance, and each
time a value was inserted before it, it moved right by at most one slot while its rank grew by
one and its target slot by two. So the rebalance moves values starting from the right end,
each into a slot that is already free.

## Cost

With gaps spread evenly, a new value lands in or next to a gap and shifts little. Bender,
Farach-Colton and Mosteiro showed that with random input order the shifts cost `O(log n)` per
insertion with high probability, so the whole sort takes `O(n log n)`. The rebalances add
`O(n)` in total, because each one moves twice as many values as the one before.

Compare with binary insertion sort on the same inputs:

| Input | Shifts here | Shifts in binary insertion sort |
|---|---|---|
| Random, 12 values | 3 | 32 |
| Already sorted | 0 | 0 |
| Reversed | 26 | 66 |

The price is memory, a shelf of `2n` slots here, and extra reads: a probe that lands in a gap
costs a read per empty slot it passes. **Random, 12 values** reads the shelf 75 times,
counting the rebalances and the final pass.

## Pitfalls

- **Adversarial order.** Choose **Reversed: every value goes at the front**. Every new value
  belongs before everything else, the gaps at the front fill up at once, and the shifts pile
  up until the next rebalance. The worst case is still `O(n²)`; the `O(n log n)` bound is for
  random insertion order, which is why some versions shuffle the input first.
- **Binary search over gaps.** A probe on an empty slot must look for a neighbouring value;
  treating the gap as a value (or as zero) breaks the search.
- **Rebalancing in the wrong direction.** Values move right, so they must be moved starting
  from the right end, or one overwrites another.
- **Too few gaps.** With a shelf only slightly longer than `n`, the gaps run out between
  rebalances and the shifts come back.

## In practice

Library sort was published by Michael Bender, Martín Farach-Colton and Miguel Mosteiro in
2006. It is rarely used as a general sort, because quicksort and merge sort are faster and
need no extra room. Its idea is common, though: **packed memory arrays** keep sorted data in
an array with gaps so that insertions stay cheap, and are used for cache-friendly ordered
sets and graph storage; B-tree pages leave free space for the same reason; and on-disk files
are often laid out with slack so that rows can be inserted in place.
