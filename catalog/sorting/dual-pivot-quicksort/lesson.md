## The idea

Quicksort splits a range around one pivot. Dual-pivot quicksort takes **two**, `p` from the
left end and `q` from the right end, swapped first if need be so that `p ≤ q`. It splits the
range into three parts: values below `p`, values between `p` and `q`, and values above `q`.
Both pivots then drop into their final places, and the three parts are sorted the same way.

The two pivot bars are marked at the ends of the `subarray` bracket. Three pointers sweep
the range:

- `k` moves right, looking at one value at a time;
- `lt` is where the next value smaller than `p` goes, so everything left of it is small;
- `gt` is where the next value larger than `q` goes, so everything right of it is large.

A value smaller than `p` is swapped back to `lt`. A value larger than `q` is swapped with the
value at `gt`; `gt` first steps left over values that are already large, and the value that
comes back to `k` is checked once more against `p`. A value in between stays where it is.
When `k` passes `gt`, the pivots are swapped to `lt` and `gt` and turn green.

## Why it works

During the sweep the range is in five parts:

- `a[lo]` is `p` and `a[hi]` is `q`;
- `a[lo+1..lt-1]` is smaller than `p`;
- `a[lt..k-1]` is between `p` and `q`, both included;
- `a[k..gt]` has not been examined;
- `a[gt+1..hi-1]` is larger than `q`.

Each step keeps this true and shrinks the unexamined part. When it is empty, swapping `p`
with the last small value and `q` with the first large one puts each pivot between the parts
it separates, which is its place in the sorted order.

## Cost

On random input the expected number of comparisons is about `1.9 n ln n`, a little less than
the `2 n ln n` of classic quicksort. On **Random, 16 values** the Operations panel shows 47
comparisons and 25 swaps, against 46 and 40 for the same input in the Quicksort topic, whose
one-pivot partition swaps more. The recursion is shallower too, because each call splits
into three: 4 calls deep instead of 6. The real advantage on modern machines is fewer passes
over memory, which counts for more than comparisons.

The worst case is still `O(n²)`. In **Already sorted** the pivots are the smallest and largest
values of every range, so each call removes only two values: the call stack grows 7 deep for
12 values, and the comparisons count up as in plain quicksort.

**Few distinct values** shows a weakness: when both pivots are equal, the middle part holds
nothing but copies of them and is still sorted again. That costs 77 comparisons here, against
56 for three-way quicksort.

## Pitfalls

- **Not re-checking the value that comes back from `gt`.** It may be smaller than `p`, and must
  then go to `lt`; `k` advances only after that check.
- **Swapping the pivots first.** If `a[lo] > a[hi]`, swap them before anything else, or the
  middle part is empty by definition and the partition goes wrong.
- **Equal pivots.** Production versions treat `p == q` specially, sorting the middle part only
  when the pivots differ.
- **Fixed pivot positions.** Taking the end values is what makes sorted input quadratic. Real
  versions pick the pivots from a small sorted sample spread across the range.

## In practice

Vladimir Yaroslavskiy's dual-pivot quicksort replaced the classic version in Java 7, and
`Arrays.sort` on arrays of primitives still uses it, with pivots taken from five sample
values and insertion sort for short ranges. Objects are sorted with Timsort instead, because
it is stable. Later analyses, by Wild and Nebel among others, found that the saving in
comparisons is too small to explain the speed-up; what matters is that it reads less memory
than classic quicksort.
