## The idea

Graham scan finds the convex hull of `n` points in `O(n log n)` time, however few corners the
hull has. Jarvis march takes `O(n·h)` time for `h` corners: fast when `h` is small, slow when
it is large. Chan's algorithm gets the best of both, `O(n log h)`, by guessing `h`.

Call the guess `m`; it starts at 4 and is shown as `m`, with the guess number as `attempt`.
The points are split, in input order, into groups of `m`. Each group gets its own colour, and
its small hull, found by Graham scan, is outlined. Points inside their own group's small hull
can never be corners of the whole hull, so they turn grey at once.

Then the wrap starts at the lowest point, as in Jarvis march, and grows as an orange line.
From the current corner, each small hull offers one candidate: its tangent, the corner that
has the whole small hull on its left. The candidates turn yellow. The best of them, the one
with every other candidate on its left, is the next corner of the whole hull and turns red.
The player links the current corner to each corner the tangent search looks at.

The wrap is allowed `m` steps. If it is back at the start in time, it closes and turns green,
and `corners` gives `h`. If not, the hull has more than `m` corners: a note says so, the
groups are dissolved, and the algorithm starts again with `m` squared.

## Why it works

Each step of the wrap is a step of Jarvis march, only with fewer candidates. The next corner
of the whole hull, seen from the current one, is the point with everything to its left. That
point is a corner of the small hull of its own group, and from outside a convex polygon the
corner with the whole polygon to its left is the tangent. So the best tangent is the best
point overall.

The tangent itself is found by binary search, not by trying every corner of the small hull.
Walking round a convex polygon seen from outside, the corners get better up to the tangent and
then worse: there is one valley. Whether the step from corner `i` to `i + 1` goes downhill,
and whether corner `i` beats corner 0, say on which side of the tangent `i` lies. That takes
`O(log m)` tests instead of `m`.

Squaring the guess keeps the wasted work small. The guesses run `4, 16, 256, …`, and the
attempt that succeeds has `m < h²`. Every attempt costs `O(n log m)`, and `log m` doubles from
one attempt to the next, so the total is dominated by the last: `O(n log h)`.

## Cost

One attempt with guess `m` makes `n/m` small hulls of `m` points, `O(n log m)` in all. The
wrap takes at most `m` steps, and each asks `n/m` small hulls for a tangent at `O(log m)`
each, which is again `O(n log m)`. Summed over the squared guesses, the time is `O(n log h)`.
The memory is `O(n)`.

**Three corners: the first guess is enough** has 20 points in a triangle. The first guess,
`m = 4`, already exceeds the three corners, and the wrap closes after three steps with 23
tangent probes. **Nine corners: m = 4 fails, m = 16 succeeds** spends four steps of the wrap
on six small hulls, gives up, and then succeeds with two groups. **Every point is a corner:
three guesses** puts 18 points on a circle. Both `m = 4` and `m = 16` fail, and the third
guess is capped at `n = 18`: one group holding every point, so the Graham scan does all the
work and the wrap just reads the hull off.

## Pitfalls

- **The tangent search on a corner of its own hull.** When the current corner belongs to a
  small hull, the tangent from that hull is simply the next corner round it. The binary
  search assumes the point is outside the polygon and fails otherwise.
- **Points in line.** Two candidates in the same direction compare as equal by the turn test.
  The farther one must win, or the wrap stops at a point in the middle of a side. Grey points
  on a small hull's edge must likewise be left out of the small hull.
- **Do not double the guess.** Doubling also gives the right answer, but the attempts then cost
  `O(n log h)` each, and there are `log h` of them.
- **The guess can exceed `n`.** It is capped at `n`, as in **Every point is a corner**, where
  `16² = 256` would be pointless.
- **Floating-point coordinates.** The turn test is a cross product. For nearly collinear
  points rounding can flip its sign, and the binary search, which relies on consistent
  answers, can then go astray.

## In practice

Chan's algorithm is optimal in theory: no comparison-based method beats `O(n log h)`. In
practice the constant factors are larger than those of Andrew's monotone chain or quickhull,
which most libraries use. Its ideas travel well, though. Guessing an output size and
squaring the guess appears in other output-sensitive algorithms, and the same scheme extends
the hull to three dimensions in `O(n log h)` time.
