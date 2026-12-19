// Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning.
package grahamscan

import (
	"slices"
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

// cross is twice the signed area of the triangle o, a, b. Positive when the walk o -> a -> b turns left
// (counter-clockwise), negative when it turns right, zero when the three points lie on one line.
func cross(plane *algoviz.Plane, o, a, b int) float64 {
	ax := plane.X(a) - plane.X(o)
	ay := plane.Y(a) - plane.Y(o)
	bx := plane.X(b) - plane.X(o)
	by := plane.Y(b) - plane.Y(o)
	return ax*by - ay*bx
}

// distance2 is the squared distance between two points: enough to tell which of two is nearer.
func distance2(plane *algoviz.Plane, a, b int) float64 {
	dx := plane.X(b) - plane.X(a)
	dy := plane.Y(b) - plane.Y(a)
	return dx*dx + dy*dy
}

// lowest is the lowest point, and the leftmost of those if several are equally low. It is always a corner.
func lowest(plane *algoviz.Plane, points []int) int {
	best := points[0]
	for _, p := range points {
		if plane.Y(p) < plane.Y(best) || (plane.Y(p) == plane.Y(best) && plane.X(p) < plane.X(best)) {
			best = p
		}
	}
	return best
}

// byAngle orders two points by the direction in which the pivot sees them, counter-clockwise: negative when
// a comes first. No angle is computed: a comes first exactly when pivot -> a -> b turns left.
func byAngle(plane *algoviz.Plane, pivot, a, b int) int {
	turn := cross(plane, pivot, a, b)
	if turn != 0 {
		if turn > 0 {
			return -1
		}
		return 1
	}
	// The same direction: the nearer one first, so that the scan meets the farther one later.
	near := distance2(plane, pivot, a)
	far := distance2(plane, pivot, b)
	if near != far {
		if near < far {
			return -1
		}
		return 1
	}
	return a - b
}

// turnsLeft is the turn test: does the walk a -> b -> c turn left at b?
func turnsLeft(plane *algoviz.Plane, t *algoviz.Tracer, a, b, c int) bool {
	plane.Pair(b, c)
	turn := cross(plane, a, b, c)
	switch {
	case turn > 0:
		t.Set("turn", "left")
	case turn < 0:
		t.Set("turn", "right")
	default:
		t.Set("turn", "straight")
	}
	return turn > 0
}

// corners is where the points are, for drawing a line through them.
func corners(plane *algoviz.Plane, points []int) [][2]float64 {
	var positions [][2]float64
	for _, p := range points {
		positions = append(positions, [2]float64{plane.X(p), plane.Y(p)})
	}
	return positions
}

// grahamScan returns the corners of the convex hull, counter-clockwise from the lowest point.
func grahamScan(plane *algoviz.Plane, t *algoviz.Tracer, points []int) []int {
	pivot := lowest(plane, points)
	plane.Mark(pivot, "pivot")
	order := []int{pivot}
	for _, p := range points {
		if p != pivot {
			order = append(order, p)
		}
	}
	slices.SortStableFunc(order[1:], func(a, b int) int { return byAngle(plane, pivot, a, b) })
	plane.Path("sorted order", corners(plane, order), true, nil)

	hull := []int{pivot} // a stack: the last element is the top
	plane.Path("hull", corners(plane, hull), false, "active")
	for _, p := range order[1:] {
		// While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
		for len(hull) >= 2 && !turnsLeft(plane, t, hull[len(hull)-2], hull[len(hull)-1], p) {
			plane.Mark(hull[len(hull)-1], "rejected")
			hull = hull[:len(hull)-1]
			plane.Path("hull", corners(plane, hull), false, "active")
		}
		hull = append(hull, p)
		plane.Extend("hull", plane.X(p), plane.Y(p))
	}

	plane.Path("sorted order", nil, false, nil)
	plane.Path("hull", corners(plane, hull), true, "done")
	t.Set("corners", len(hull))
	return hull
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var points []int
	for _, point := range input.Get("points").Items() {
		points = append(points, plane.AddPoint(point.At(0).Float(), point.At(1).Float(), name(len(points)), "dot"))
	}
	grahamScan(plane, t, points)
}
