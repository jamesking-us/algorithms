## The idea

The array holds only 0s, 1s and 2s, like the three stripes of the Dutch flag, and they must end
up in that order. Counting each kind and rewriting the array works, but it takes two passes.
Dijkstra's version does it in **one pass, in place**, with three pointers.

The pointers split the array into four regions: 0s before `low`, 1s from `low` up to `mid`,
the **unknown** part from `mid` to `high` (the bright range), and 2s after `high`. Each step
looks at `a[mid]`, the first unknown value:

- a 0 is swapped to `low`, and both `low` and `mid` move on;
- a 1 is already in place, and `mid` moves on;
- a 2 is swapped to `high`, and `high` moves back.

Settled 0s and 2s turn green; 1s that have been passed turn blue. When the unknown range is
empty, the array is sorted.

## Why it works

The four regions are the invariant: **`a[0 .. low-1]` are 0s, `a[low .. mid-1]` are 1s,
`a[high+1 .. n-1]` are 2s**, and nothing is known about `a[mid .. high]`. At the start the first
three regions are empty.

Each case keeps it true. Swapping a 0 to `low` puts it at the end of the 0s; what comes back to
`mid` is the first of the 1s (or the 0 itself, when there are no 1s yet), which is why `mid` may
move on. Swapping a 2 to `high` puts it at the front of the 2s, but what comes back to `mid` has
not been looked at, so `mid` stays. Every step shrinks the unknown region by one, so after
exactly `n` steps it is empty and only the three sorted regions are left.

## Cost

`n` reads and at most `n` swaps, `O(n)` time and `O(1)` memory, in a single pass. The counting
alternative reads everything once and writes everything once, and it only works because the
values are plain numbers; Dijkstra's method moves whole records, so it also partitions objects
by a key with three possible answers.

**Reversed: 2s first** sends every 2 to the back one swap at a time while the 0s come forward.
**Already sorted** still swaps: each 0 with itself, and each 2 with the 2 at the end of the
unknown region. **Only 0s and 2s** has an empty middle stripe.

## Pitfalls

- **Moving `mid` after swapping in a 2.** The value that arrives at `mid` comes from the unknown
  region and must be examined. Skipping it can leave a 0 or a 2 among the 1s.
- **Stopping one step early.** The loop runs while `mid <= high`; with `<` the last unknown
  value is never examined.
- **`high` below zero.** In languages with unsigned sizes, `high = n - 1` on an empty array, or
  `high -= 1` past the start, wraps around. Use signed indices.
- **Not stable.** Equal values change their relative order, which matters when they are
  records with other fields.

## In practice

The same three-way split is the partition step of quicksort for arrays with many equal keys:
everything less than the pivot, equal to it, and greater. Equal keys are then never touched
again, so an array with few distinct values sorts in close to linear time. Bentley and
McIlroy's engineered quicksort builds on it, and the dual-pivot quicksort behind Java's
`Arrays.sort` for primitives splits into three parts in the same pointer-driven way, around two
pivots. It is also the textbook answer to "sort colours" and to any split by a predicate with
three outcomes.
