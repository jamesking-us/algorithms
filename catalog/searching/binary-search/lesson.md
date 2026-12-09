## The idea

The array is **sorted**. Look at the middle element of the range that could still contain the
target. If it is the target, stop. If it is smaller, the target can only be to its right; if
it is larger, only to its left. One comparison throws away half of the range.

The bright bars are the search range, from `lo` to `hi`. Every probe at `mid` dims half of
them.

## Why it works

One statement stays true from start to finish: **if the target is in the array, it is
somewhere in `lo .. hi`.**

It is true at the start, when the range is the whole array. When `a[mid]` is smaller than
the target, so is everything to the left of `mid`, because the array is sorted; moving `lo`
to `mid + 1` discards only values that cannot match. The other case is the mirror image.

The range gets smaller at every step, so the loop ends: either on a match, or with an empty
range, and then the statement says the target is nowhere.

## Cost

Each probe halves the range, so there are at most `⌊log₂ n⌋ + 1` probes: 5 for the 16 values
here, 20 for a million, 30 for a billion.

Choose **Last element** to see all 5. **Found on the first probe** is the best case: the
target happens to sit exactly in the middle.

## Pitfalls

- **Unsorted input.** The result is meaningless and nothing warns you.
- **Overflow in the midpoint.** `(lo + hi) / 2` overflows a fixed-width integer when the
  array is very large. `lo + (hi - lo) / 2` does not.
- **Off by one.** Writing `lo = mid` instead of `lo = mid + 1` loops forever once the range
  is down to one or two elements.
- **Duplicates.** If the target occurs several times, this returns whichever copy a probe
  lands on. To get the first or the last, use lower and upper bound.

## In practice

You rarely write it yourself. C++ has `std::binary_search` (which only answers yes or no) and
`std::lower_bound`, Python has the `bisect` module, Java has `Arrays.binarySearch` and .NET
has `Array.BinarySearch`. The Java and .NET methods return a negative number when the target
is absent, and that number encodes where the target would be inserted.

The midpoint overflow is not a textbook curiosity: it was found in Java's own
`Arrays.binarySearch` in 2006, years after the code shipped.

The same halving works on anything ordered, not just arrays: `git bisect` finds the commit
that introduced a bug by binary search over history.
