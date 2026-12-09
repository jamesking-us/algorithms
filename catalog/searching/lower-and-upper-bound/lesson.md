## The idea

In a sorted array, equal values sit next to each other. Two positions describe the run of
values equal to a target:

- the **lower bound**: the first position whose value is *not less than* the target;
- the **upper bound**: the first position whose value is *greater than* the target.

The values equal to the target are exactly the positions from `lower` up to, but not
including, `upper`, so there are `upper - lower` of them. If the target is absent the two
bounds are the same position: the place where it would be inserted to keep the array sorted.

Each bound is found by a binary search that never stops early. On screen the two searches run
one after the other and leave the pointers `lower` and `upper` behind; the bars between them,
the values equal to the target, turn orange. Note that `hi` starts one step past the last
bar: "past the end" is a legitimate answer.

## Why it works

For the lower bound, two statements hold throughout:

- every value to the left of `lo` is less than the target;
- every value at `hi` or beyond is not less than the target.

The bright bars, `lo .. hi-1`, are the ones not yet classified. Each probe classifies
`a[mid]` and, because the array is sorted, everything on one side of it. When `lo` meets `hi`
nothing is left unclassified, and `lo` is the first position that is not less than the
target.

The upper bound is the same argument with "less than or equal to" in place of "less than".

## Cost

There is no lucky early exit: each search always runs until its range is empty. That takes
about `log₂ n` probes whatever the target is: 4 or 5 per search for the 16 values here.

## Pitfalls

- **Mixing up `<` and `<=`.** That one character is the whole difference between the two
  functions.
- **Starting `hi` at `n - 1`.** Then the search can never answer "past the end". Choose
  **Larger than every value** to see both bounds finish there.
- **Writing `hi = mid - 1`.** Position `mid` may be the answer, so it has to stay reachable:
  `hi = mid`.
- **Using the result without checking it.** The lower bound may be `n`, or may point at a
  larger value. The target is present only if `lower < n` and `a[lower]` equals it.

## In practice

C++ calls these `std::lower_bound`, `std::upper_bound` and, for both at once,
`std::equal_range`. Python calls them `bisect.bisect_left` and `bisect.bisect_right`.
Java's `Arrays.binarySearch` and .NET's `Array.BinarySearch` do not promise which of several
equal elements they return, so in those languages these two loops are often written by hand.

They answer more than "where is it?". The number of values between `x` and `y` inclusive is
`upper_bound(y) - lower_bound(x)`, and the lower bound is where to insert a new value so the
array stays sorted.
