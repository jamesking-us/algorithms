## The idea

Take a sorted array and rotate it: cut it somewhere and move the front part to the end. The
values here, `30 35 41 ... 80 3 8 ... 26`, rise, drop once at the **break**, and rise again.
The array is no longer sorted, so plain binary search fails; but it is still sorted almost
everywhere, and that is enough.

Cut the search range `lo..hi` at `mid`. The break lies in at most one of the two halves, so
**at least one half is sorted**, and one comparison tells which: if `a[lo] <= a[mid]`, the
left half `a[lo..mid]` rises; otherwise the break is in it, and the right half `a[mid..hi]`
rises. For the sorted half, two comparisons with its ends say whether the target could be
inside it. If it could, keep that half; if not, keep the other one.

On screen, the bracket `search` is the range still in play and `sorted half` the half that was
found to be in order; the caption spells out the range check, and the bars that are ruled
out turn grey.

## Why it works

The statement that stays true is the same as in binary search: **if the target is in the
array, it is in `a[lo..hi]`.** And `a[lo..hi]` is always a rotated sorted array itself, so the
argument repeats at every step.

The values are distinct, and a rotated sorted array drops at most once: after the drop, every
value is smaller than every value before it. So if `a[lo] <= a[mid]`, the drop cannot lie
between `lo` and `mid`, and that half is sorted; otherwise the drop is in it, and `a[mid..hi]`
is sorted. In a sorted half the target can be present only if it lies between the half's
ends, which is exactly the check in the caption. If it does not, it can only be in the other
half.

## Cost

Each step reads two or three values (`a[mid]`, `a[lo]`, and sometimes `a[hi]`) and halves the
range, so the search makes `O(log n)` steps: at most 5 here, for 16 values.
**Target before the break** is found on the second probe; **Target after the break** and
**Not in the array** take four steps each. **Not rotated at all** behaves like plain binary
search, because the left half is always the sorted one.

## Pitfalls

- **Duplicates.** With repeated values the test `a[lo] <= a[mid]` no longer decides which half
  is sorted: in `2 2 2 3 2` and `2 3 2 2 2`, `a[lo]`, `a[mid]` and `a[hi]` are all equal, but
  the 3 is on different sides. The usual fix moves `lo` one step when the three are equal,
  which makes the worst case `O(n)`, and no fix can do better.
- **Strict or non-strict comparisons.** When `lo == mid` the left half is one value and is
  sorted; `a[lo] <= a[mid]` must allow equality for that case.
- **Checking only one end.** Knowing the left half is sorted, `target < a[mid]` alone is not
  enough: the target must also be at least `a[lo]`.
- **Finding the break first.** A separate binary search for the smallest value, then a normal
  binary search on the right part, also works, but it takes two passes.

## In practice

Rotated arrays turn up as circular buffers that were filled in sorted order, as sorted logs
that wrapped around, and in ring-shaped key spaces. The question is a classic interview
problem because it tests whether the binary search invariant is understood rather than
memorised. The same "which side is still ordered" reasoning finds the rotation point, the
minimum of a rotated array, in `O(log n)`.
