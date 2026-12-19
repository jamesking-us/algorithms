// Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time.
package jarvismarch

import (
	"strconv"

	"algoviz"
)

// name gives point names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// cross is twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line from
// o through a, negative when it lies to the right, zero when the three points lie on one line.
func cross(plane *algoviz.Plane, o, a, b int) float64 {
	ax := plane.X(a) - plane.X(o)
	ay := plane.Y(a) - plane.Y(o)
	bx := plane.X(b) - plane.X(o)
	by := plane.Y(b) - plane.Y(o)
	return ax*by - ay*bx
}

// distance2 is the squared distance between two points: enough to tell which of two is farther.
func distance2(plane *algoviz.Plane, a, b int) float64 {
	dx := plane.X(b) - plane.X(a)
	dy := plane.Y(b) - plane.Y(a)
	return dx*dx + dy*dy
}

// leftmost is the leftmost point, and the lowest of those if several are equally far left. It is always a corner.
func leftmost(plane *algoviz.Plane, points []int) int {
	best := points[0]
	for _, p := range points {
		if plane.X(p) < plane.X(best) || (plane.X(p) == plane.X(best) && plane.Y(p) < plane.Y(best)) {
			best = p
		}
	}
	return best
}

// edge is the two ends of the segment from a to b, for drawing it.
func edge(plane *algoviz.Plane, a, b int) [][2]float64 {
	return [][2]float64{{plane.X(a), plane.Y(a)}, {plane.X(b), plane.Y(b)}}
}

// jarvisMarch returns the corners of the convex hull, counter-clockwise from the leftmost point.
// The points must be distinct.
func jarvisMarch(plane *algoviz.Plane, t *algoviz.Tracer, points []int) []int {
	start := leftmost(plane, points)
	hull := []int{start}
	plane.Mark(start, "done")
	plane.Path("hull", [][2]float64{{plane.X(start), plane.Y(start)}}, false, "done")
	tests := 0
	current := start
	for len(points) > 1 {
		// Guess any other point, then let every point to the right of the guessed edge replace the guess.
		candidate := points[0]
		if candidate == current {
			candidate = points[1]
		}
		plane.Path("candidate edge", edge(plane, current, candidate), false, "active")
		for _, q := range points {
			if q == current || q == candidate {
				continue
			}
			plane.Pair(candidate, q)
			turn := cross(plane, current, candidate, q)
			tests++
			// On the same line the farther point wins: the nearer one is on the edge, not a corner.
			farther := distance2(plane, current, q) > distance2(plane, current, candidate)
			if turn < 0 || (turn == 0 && farther) {
				candidate = q
				plane.Path("candidate edge", edge(plane, current, candidate), false, "active")
			}
		}
		// Nothing lies to the right of this edge, so it is an edge of the hull.
		t.Set("turn tests", tests)
		plane.Extend("hull", plane.X(candidate), plane.Y(candidate))
		if candidate == start {
			break // wrapped all the way round
		}
		hull = append(hull, candidate)
		plane.Mark(candidate, "done")
		current = candidate
	}
	plane.Path("candidate edge", nil, false, nil)
	t.Set("corners", len(hull))
	return hull
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var points []int
	for _, point := range input.Get("points").Items() {
		points = append(points, plane.AddPoint(point.At(0).Float(), point.At(1).Float(), name(len(points)), "dot"))
	}
	jarvisMarch(plane, t, points)
}
