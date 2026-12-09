## The idea

Given a set of points, find the smallest circle that contains them all. It is touched by
two of the points, at the ends of a diameter, or by three. Trying every pair and every
triple would take `O(n⁴)`. Welzl's algorithm takes expected `O(n)`, using one idea and a
shuffle.

The idea: add the points one at a time, keeping the smallest circle around the points added
so far. If the next point is inside, nothing changes. If it is outside, the new smallest
circle must pass through it. So the algorithm builds that circle again from scratch, but
with the new point **held on the circle**, which is a smaller problem: it has one fewer
point to find on the boundary. Inside that, a second point outside is held as well, and with
two points held, a third point outside fixes the circle through all three.

The points are shuffled first with the seeded generator and numbered in the order they will
be added. Each test flashes the point, and `test` says whether it is inside or outside. A
point that is held on the circle turns pink. Points already added are blue. The orange
circle is the current one, and `radius²` its squared radius: 0 when the circle has shrunk
to the held point alone. At the end the circle turns green, and the two or three points on
it are marked.

The code is three nested loops, one per held point:

    for i:            if point i is outside: circle = just i
        for j < i:    if point j is outside: circle = diameter i, j
            for k < j: if point k is outside: circle through i, j, k

This is Welzl's recursion written out, in the form found in de Berg et al.'s textbook.

## Why it works

Suppose the smallest circle of the first `i` points does not contain point `i + 1`. Then the
smallest circle of all `i + 1` points has point `i + 1` on its edge. If it did not, it could
be shrunk towards the old circle, which contains the first `i` points, without losing point
`i + 1`, and it would not be the smallest. The same argument applies with one or two points
already held: a point outside the smallest circle that has those points on its edge must be
on the edge of the next one too. Three held points are enough, because three points fix a
circle.

The smallest circle is also unique: if there were two, the circle through the points where
they cross, centred between their centres, would be smaller and still contain everything.

Every decision is exact. Whether a point is inside the circle through `a`, `b`, `c` is the
sign of an integer determinant, the same in-circle test Delaunay triangulation uses. For
the circle on the diameter `ab`, a point `p` is inside exactly when the angle `apb` is a
right angle or more, which is the sign of the dot product of `a − p` and `b − p`. The centre
and `radius²` are fractions, divided out only for drawing.

## Cost

The outer loop tests every point once. Point `i` lands outside only if it is one of the two
or three points on the circle of the first `i`, and with the points in random order that
happens with probability at most `3 / i`. When it does, the middle loop costs `O(i)`. So the
expected cost of the outer loop is the sum of `3 / i · i`, which is `O(n)`, and the same
argument applies to the middle loop. Expected `O(n)` in total, whatever the points are.

The shuffle is what matters. **A scattered cloud** with seed 1 makes 68 tests.
**The same cloud in a luckier order** finds the same circle, with the same `radius²` of
86.5, in 16, because the points on the final circle come early. **Two points far apart
decide it** makes 48 tests and **Three points decide it** 25.

In a bad order, for example points sorted so that each new one is outside, the work is
cubic. The shuffle makes that order as unlikely as any other.

## Pitfalls

- **Skipping the shuffle.** Points that arrive in a structured order, sorted by `x` or
  along a curve, can make every new point fall outside, and the expected linear time is
  gone. The analysis only holds for a random order.
- **Three points on one line.** The circle through three collinear points does not exist.
  The algorithm never asks for one when the tests are exact, because the third point is
  then inside the circle on the diameter of the other two. With floating-point tests,
  rounding can break that promise; guard the division.
- **Inside or on.** A point on the circle counts as inside. Treating it as outside makes
  the algorithm rebuild circles for nothing, and a duplicate of a held point would then ask
  for a circle through two equal points, which has no single answer.
- **Recursion depth.** Welzl's original recursive formulation recurses once per point and
  can overflow the stack for large inputs. The loop form here does not.

## In practice

The smallest enclosing circle is used for bounding spheres in collision detection and ray
tracing, for placing a facility so that the farthest customer is as near as possible, and
as a simple summary of a cluster of points. The same algorithm works in three dimensions,
with four held points for a sphere.

Many problems of this kind, the smallest enclosing ellipse or the solution of a linear
program in two or three variables, are solved the same way: add the constraints in random
order and rebuild only when a new one is violated. Seidel's algorithm for linear
programming is the best-known relative.
