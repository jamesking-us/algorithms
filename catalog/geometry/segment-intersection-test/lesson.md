## The idea

Two segments are given by their ends: `P`, `Q` and `R`, `S`. Do they have a point in
common? The answer is a yes or no. The point itself is not computed, and nothing is
divided.

The only tool is the **orientation** of three points: walking from the first to the
second and on toward the third, does the path turn left, turn right, or go straight on?
It is the sign of a cross product.

Four orientations are computed, and the variables show them: `PQR` and `PQS` say on which
side of the line through `P` and `Q` the points `R` and `S` lie. `RSP` and `RSQ` say the
same about `P` and `Q` and the line through `R` and `S`. For each one the player links the
two points that end the walk.

The **general case**: `R` and `S` are on opposite sides of `PQ`, and `P` and `Q` are on
opposite sides of `RS`. Then the segments cross.

The **special cases**: an orientation is "collinear", so one end lies on the other
segment's line. The segments meet if that end is also between the other segment's two
ends.

If neither applies, the segments do not intersect. A caption gives the reason each time.
The segments turn green if they intersect and grey if they do not. `case` names the pair
on screen.

## Why it works

If `R` and `S` are on opposite sides of the line `PQ`, the segment `RS` crosses that line
somewhere. If `P` and `Q` are also on opposite sides of the line `RS`, the segment `PQ`
crosses that line too. Two lines that are not parallel meet in one point, so both
crossings are that point, and it lies on both segments.

If the segments meet but do not cross like this, they touch: an end of one lies on the
other. That end is collinear with the other segment's ends, so one of the four
orientations is "collinear", and the point is between those ends. This covers a shared
end, a T-junction, and two overlapping segments on one line.

To check "between" for a point already known to be on the line, compare coordinates: its
`x` must be within the `x` range of the two ends and its `y` within their `y` range.

## Cost

Constant: four cross products, each two multiplications and a few subtractions, and at
most four range checks.

**Six cases side by side** shows the six situations: a crossing, two segments apart, a
shared end, a T-junction, and two pairs on one line, overlapping and apart. In **All on one
line** every orientation is "collinear", so only the range checks decide. **Near misses**
has four pairs where a careless test says yes.

## Pitfalls

- **Solving for the crossing point** instead. The formula divides by a value that is zero
  for parallel segments and tiny for nearly parallel ones.
- **Leaving out the special cases.** The general case alone answers "do they cross
  properly". Whether touching counts depends on the task, so decide it on purpose.
- **Checking "between" without checking "collinear".** The range check is only valid for a
  point on the line. In **Near misses**, "on the line, past the end" has an end on the
  other segment's line but outside the segment.
- **Segments of length zero.** If `P` equals `Q`, both of its orientations are
  "collinear". The special cases still give the right answer.
- **Floating-point coordinates.** For three points nearly on a line, rounding can give the
  wrong sign. Whole-number coordinates are exact, as long as the products do not overflow:
  they need twice as many bits as the coordinates.

## In practice

This test is a building block. Checking whether a polygon crosses itself, cutting one
shape with another, finding what a line of sight hits, and overlaying two maps all ask it
many times. Real code first compares the two bounding boxes, which rejects most pairs with
four comparisons.

Testing all pairs among `n` segments takes `n(n − 1) / 2` tests. A sweep line that keeps
the segments in order of height finds all `k` intersections in `O((n + k) log n)`.

Where the inputs are floating-point and a wrong answer cannot be tolerated, libraries use
exact predicates: the orientation is computed quickly first, and again with more precision
only when the quick result is too close to zero to trust.
