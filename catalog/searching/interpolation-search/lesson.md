## The idea

Binary search always probes the middle and ignores what the values say. But to find "Young"
in a phone book you open it near the end, not in the middle. Interpolation search does the
same: it assumes the values grow evenly between `a[lo]` and `a[hi]` and probes where the
target would sit on that straight line:

`probe = lo + (target - a[lo]) × (hi - lo) / (a[hi] - a[lo])`

Then it narrows the range exactly as binary search does.

Each round reads the two ends of the bright range and then the bar at `probe`. Choose
**Evenly spaced values**: the tops of the bars form a straight line, so the very first guess
is right.

## Why it works

The statement that holds throughout is the one from binary search: **if the target is in the
array, it is somewhere in `lo .. hi`.** Because the array is sorted, probing *any* position
inside the range and discarding the side that cannot match keeps it true. The formula only
decides which position to probe, so it affects the speed and not the correctness.

Before each guess the loop checks that the target is between `a[lo]` and `a[hi]`. That check
keeps the guess inside the range, and it is also how an absent target is detected: as soon as
the target is smaller than `a[lo]` or larger than `a[hi]`, it cannot be there.

## Cost

| Case | Probes | When |
|---|---|---|
| Best | `1` | The values are evenly spaced |
| Average | about `log₂ log₂ n` | The values are spread uniformly |
| Worst | `n` | The values grow very unevenly |

For a billion uniformly spread values, `log₂ log₂ n` is about 5, where binary search needs 30
probes.

Choose **Skewed values**. The last value is so much larger than the rest that every guess
lands on `lo` or right next to it, and the search crawls one position at a time: a linear
search that also does arithmetic.

## Pitfalls

- **Dividing by zero.** When `a[lo]` equals `a[hi]` the formula has a zero denominator. That
  case has to be handled separately.
- **Overflow.** `(target - a[lo]) × (hi - lo)` can be far larger than either factor. Compute
  it in a wider integer type.
- **Uneven data.** Values that grow exponentially or come in clusters push the cost towards
  `O(n)`. Binary search has no bad inputs.
- **Each round costs more.** Three reads, a multiplication and a division, against one read
  for binary search. On a small array in memory that can cancel the saving in probes.

## In practice

It is uncommon. None of the standard libraries of C++, Python, Java or .NET includes it;
their functions for searching sorted data are binary searches. Interpolation pays off when
each probe is expensive, such as a disk read or a network request, and the keys are known to
be evenly spread, as timestamps and sequential identifiers often are. One compromise is to
interpolate for the first probe or two and then switch to binary search, which keeps the
worst case logarithmic.
