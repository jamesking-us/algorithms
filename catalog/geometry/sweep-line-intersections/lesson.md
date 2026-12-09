## The idea

Given `n` line segments, report every point where two of them cross. Testing every pair
works, but takes `n(n−1)/2` tests even when nothing crosses. The Bentley–Ottmann algorithm
tests far fewer pairs, by sweeping a vertical line across the plane from left to right.

At any moment the sweep line, drawn in pink, cuts some of the segments, and they cross it
in some order from bottom to top. That order is the **status**, shown as a variable. Two
segments can only cross if, just before the crossing, they are next to each other in the
status: nothing can lie between them at that point. So the algorithm only ever tests
segments that have just become neighbours.

The line does not move smoothly. It jumps from one **event** to the next, in order of `x`:

- **A left endpoint.** The segment is put into the status in its place and turns orange.
  It is tested against its new neighbours above and below.
- **A right endpoint.** The segment leaves the status and turns green. Its two former
  neighbours are now next to each other, so they are tested.
- **A crossing.** The point turns vermilion and is reported. The two segments swap places
  in the status, and each is tested against its new outer neighbour.

A pair being tested is drawn in yellow for a moment. If the two cross to the right of the
sweep line, and that crossing is not already known, it becomes a new event, shown as a
yellow diamond until the line reaches it. Endpoints turn blue once handled.

The variable `pairs tested` counts the tests; `brute force` is the number of pairs that
testing every pair would need.

## Why it works

Every crossing is found before the sweep line reaches it. Take two segments that cross at
`p`, and assume no other event has the same `x` as `p`. Just before `p`, nothing lies
between them on the sweep line, so they are neighbours in the status. They became
neighbours at some earlier event, an endpoint or another crossing, and every event tests
the pairs that have just become neighbours. That test found `p` and scheduled it.

The status order only changes at events: between two events no two segments cross, so
their order along the line stays the same.

Here everything is exact. Endpoints are whole numbers from 0 to 40, so a crossing's
coordinates are fractions `x = num / den`, and two events are ordered by comparing
`num₁ · den₂` with `num₂ · den₁`. Whether a segment is above another at the sweep line, and
whether two segments cross at all, are decided by the same kind of integer arithmetic, with
no rounding. Floating point is only used to tell the plane where to draw a point.

## Cost

With `k` crossings there are `2n + k` events. With the status in a balanced search tree and
the events in a priority queue, each event costs `O(log n)`, so the total is
`O((n + k) log n)`. Each event tests at most two pairs, so `pairs tested` is at most about
`2(2n + k)`. The code here keeps both as plain sorted lists, for clarity, so each event
costs `O(n)` instead; the number of tests is the same.

- **Six segments, three crossings** finds its 3 crossings with 12 tests, against 15 for
  brute force.
- **No crossings: only neighbours are ever tested** needs 10 tests: six roughly parallel
  segments, each tested only against the ones next to it.
- **Eight segments, ten crossings** shows where the sweep stops paying off: with 10 of the
  28 possible crossings present, it makes 28 tests, as many as brute force. When `k` is
  close to `n²`, simply testing every pair is better.

## Pitfalls

- **Degenerate input.** The textbook algorithm assumes general position: no vertical
  segments, no two events at the same `x`, no three segments through one point, and no
  endpoint on another segment. Real input breaks all of these. Handling them needs extra
  rules, such as ordering events by `y` after `x`, and reporting all segments through a
  point at once. The generator for this topic redraws segments until the input is in
  general position.
- **Rounding.** With floating-point coordinates, a computed crossing can land slightly to
  the left of the sweep line, or two events can come out in the wrong order. The status
  order then contradicts the geometry and crossings are missed. Exact arithmetic avoids
  this, and so do the robust geometric predicates that geometry libraries use.
- **Scheduling a crossing twice.** Two segments can become neighbours, be separated, and
  become neighbours again. Their crossing must only be added once.
- **Crossings behind the line.** After a swap, two new neighbours may cross to the left of
  the sweep line. That crossing has already been reported and must not be scheduled again.

## In practice

Sweep lines are a general technique, used for the closest pair of points, rectangle
union area, and Voronoi diagrams (Fortune's algorithm). Bentley–Ottmann itself is used for
map overlay in GIS software, for checking that a polygon does not cross itself, and in
computer-aided design. Libraries such as CGAL implement it with exact arithmetic and full
handling of degenerate cases. For segments spread out evenly, a uniform grid that tests
only segments sharing a cell is often simpler and faster.
