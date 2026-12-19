// Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain.
package monotonechain

import (
	"cmp"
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

// chain walks the points in the given order, keeping only left turns: one half of the hull. A point popped
// here is ruled out, unless it is in kept, the half found before.
func chain(plane *algoviz.Plane, t *algoviz.Tracer, order []int, label string, kept []int) []int {
	var hull []int // a stack: the last element is the top
	for _, p := range order {
		// While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
		for len(hull) >= 2 && !turnsLeft(plane, t, hull[len(hull)-2], hull[len(hull)-1], p) {
			if !slices.Contains(kept, hull[len(hull)-1]) {
				plane.Mark(hull[len(hull)-1], "rejected")
			}
			hull = hull[:len(hull)-1]
			plane.Path(label, corners(plane, hull), false, "active")
		}
		hull = append(hull, p)
		if len(hull) == 1 {
			plane.Path(label, corners(plane, hull), false, "active")
		} else {
			plane.Extend(label, plane.X(p), plane.Y(p))
		}
	}
	plane.Path(label, corners(plane, hull), false, "done")
	return hull
}

// monotoneChain returns the corners of the convex hull, counter-clockwise from the leftmost point. The points must
// be distinct.
func monotoneChain(plane *algoviz.Plane, t *algoviz.Tracer, points []int) []int {
	// Left to right, and bottom to top where x is the same. Every point has its own place.
	order := slices.Clone(points)
	slices.SortStableFunc(order, func(a, b int) int {
		if c := cmp.Compare(plane.X(a), plane.X(b)); c != 0 {
			return c
		}
		if c := cmp.Compare(plane.Y(a), plane.Y(b)); c != 0 {
			return c
		}
		return cmp.Compare(a, b)
	})
	plane.Path("sorted order", corners(plane, order), false, nil)
	var hull []int
	if len(order) <= 1 {
		hull = order
	} else {
		// The lower hull, left to right; then the upper hull, right to left.
		lower := chain(plane, t, order, "lower hull", nil)
		plane.MarkAll(lower, "done")
		// Points ruled out below may still be corners of the upper hull.
		var leftOut []int
		for _, p := range order {
			if !slices.Contains(lower, p) {
				leftOut = append(leftOut, p)
			}
		}
		if len(leftOut) > 0 {
			plane.MarkAll(leftOut, "idle")
		}
		reversed := slices.Clone(order)
		slices.Reverse(reversed)
		upper := chain(plane, t, reversed, "upper hull", lower)
		plane.MarkAll(upper, "done")
		// Each chain ends where the other starts: drop the repeats.
		hull = slices.Clone(lower[:len(lower)-1])
		hull = append(hull, upper[:len(upper)-1]...)
		plane.Path("lower hull", nil, false, nil)
		plane.Path("upper hull", nil, false, nil)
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
	monotoneChain(plane, t, points)
}
