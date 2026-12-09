## The idea

Given `n` points, find the two that are nearest to each other. Measuring every pair takes
`n(n − 1) / 2` measurements. Divide and conquer needs far fewer.

Sort the points by `x`. The picture numbers them from left to right. Then `closest(lo, hi)`
handles the points numbered `lo` to `hi`:

1. Two or three points are simply measured against each other.
2. Otherwise a vertical **dividing line**, drawn in pink, splits them into a left half and
   a right half, and each half is solved by a call of its own. The call stack shows the
   calls.
3. The nearest pair may have one point on each side of the line. Such a pair can only beat
   the best distance found so far if both points are closer to the line than that
   distance. Those points form the **strip**, the yellow box. They turn orange, and each
   is measured against the few strip points just above it.

Every measurement links two points. The best pair so far is joined by a red line, and
`best squared distance` shows how far apart they are. Distances are compared squared:
`dx² + dy²` is smaller exactly when the distance is smaller, so no square root is needed,
and for whole-number coordinates the comparison is exact. The only square root in the
program finds the width of the yellow box for the picture.

## Why it works

Any pair lies entirely in the left half, entirely in the right half, or across the line.
The two calls handle the first two kinds. Write `d` for the best distance known when they
return.

A pair across the line that is closer than `d` has both points within `d` of the line,
because the line is between them. So both are in the strip. Their heights also differ by
less than `d`. The strip is walked from bottom to top, and each point is measured against
the points above it until one is `d` or more higher. Nothing closer than `d` is skipped.

Why are only a few points measured each time? Points on the same side of the line are at
least `d` apart, since that side has already been solved. A box of width `2d` and height
`d` across the line therefore has room for at most eight points, four on each side. So
each strip point is measured against at most seven others, however many points the strip
holds.

## Cost

Each call does linear work besides its two half-size calls, which gives `O(n log n)`, the
same recurrence as merge sort.

That needs the strip in order of height without sorting it again. Each call therefore
hands back its points sorted by `y`, and the two halves are merged as in merge sort.
Sorting the strip inside every call would cost `O(n log² n)`.

**Sixteen scattered points** takes 16 measurements, where all pairs would take 120.
**Twenty-four points** takes 34 where all pairs would take 276. In **A tall, narrow cloud**
every point is in the strip of the first line, and 12 points still need only 23
measurements out of 66 possible, because each is compared only with its neighbours in
height.

In **The closest pair straddles the first line** both halves are solved first, and the
best they find is a squared distance of 16. The answer, 5, turns up last of all, in the
strip of the very first line.

## Pitfalls

- **Splitting by coordinate.** Split the sorted points by position, half and half. If
  points are sent left or right by comparing `x` with the line, many points with the same
  `x` all go to one side and the recursion stops shrinking.
- **Stopping the strip walk by count alone.** "Look at the next seven" is correct only if
  the strip is sorted by height. Stopping at the first point that is too high is easier to
  get right.
- **A strip from one side only.** The strip must contain the points near the line from
  both halves.
- **Mixing squared and plain distances.** If the best distance is kept squared, the
  distance to the line and the difference in height must be squared before comparing.
- **Overflow.** Squared distances need twice as many bits as the coordinates.

## In practice

For a few dozen points, measuring every pair is faster: the loop is short and the data
stays in the cache. For larger sets, a common alternative sweeps a line from left to right
and keeps the recent points in a tree ordered by `y`. It has the same `O(n log n)` cost
and less code. A grid of cells as wide as the best distance so far gives expected linear
time.

When the question is asked repeatedly, such as "which point is nearest to this one?", a
spatial index like a k-d tree is built once and queried many times.

The problem appears in collision warnings between aircraft or ships, in finding
near-duplicate points in measured data, and as the first step of clustering methods that
repeatedly merge the two closest groups.
