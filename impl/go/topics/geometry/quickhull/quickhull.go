// Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line.
package quickhull

import (
	"slices"
	"strconv"

	"algoviz"
)

// search builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs.
type search struct {
	plane     *algoviz.Plane
	t         *algoviz.Tracer
	hull      []int
	discarded int
}

// name gives point names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// cross is twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line
// from o through a, negative when it lies to the right, zero when the three points lie on one line.
func cross(plane *algoviz.Plane, o, a, b int) float64 {
	ax := plane.X(a) - plane.X(o)
	ay := plane.Y(a) - plane.Y(o)
	bx := plane.X(b) - plane.X(o)
	by := plane.Y(b) - plane.Y(o)
	return ax*by - ay*bx
}

// along is how far r lies in the direction from p to q, times the length of pq: a dot product.
func along(plane *algoviz.Plane, p, q, r int) float64 {
	return (plane.X(r)-plane.X(p))*(plane.X(q)-plane.X(p)) + (plane.Y(r)-plane.Y(p))*(plane.Y(q)-plane.Y(p))
}

// rightOf is the points strictly to the right of the line from p to q.
func rightOf(plane *algoviz.Plane, p, q int, points []int) []int {
	var right []int
	for _, r := range points {
		if cross(plane, p, q, r) < 0 {
			right = append(right, r)
		}
	}
	return right
}

// corners is where the points are, for drawing a line through them.
func corners(plane *algoviz.Plane, points []int) [][2]float64 {
	var positions [][2]float64
	for _, p := range points {
		positions = append(positions, [2]float64{plane.X(p), plane.Y(p)})
	}
	return positions
}

// find finds the corners between p and q. outside holds the points right of p -> q, beyond the hull so far.
func (s *search) find(p, q int, outside []int) {
	if len(outside) == 0 {
		return // p -> q is an edge of the hull
	}
	plane, t := s.plane, s.t
	t.Enter("find", "p", name(p), "q", name(q))
	plane.Path("dividing line", corners(plane, []int{p, q}), false, "pivot")
	// The point farthest from the line. The cross product is its distance times |pq|, so no
	// square root is needed. On a tie, the one nearer p: a corner, not a point between two.
	far := outside[0]
	for _, r := range outside[1:] {
		plane.Pair(far, r)
		gain := cross(plane, q, p, r) - cross(plane, q, p, far)
		if gain > 0 || (gain == 0 && along(plane, p, q, r) < along(plane, p, q, far)) {
			far = r
		}
	}
	plane.Mark(far, "done")
	s.hull = slices.Insert(s.hull, slices.Index(s.hull, p)+1, far)
	plane.Path("hull", corners(plane, s.hull), true, "active")

	// Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
	// of its two outer sides, and is searched from that side.
	plane.Path("triangle", corners(plane, []int{p, far, q}), true, "frontier")
	first := rightOf(plane, p, far, outside)
	second := rightOf(plane, far, q, outside)
	var inside []int
	for _, r := range outside {
		if r != far && !slices.Contains(first, r) && !slices.Contains(second, r) {
			inside = append(inside, r)
		}
	}
	if len(inside) > 0 {
		plane.MarkAll(inside, "rejected")
		s.discarded += len(inside)
		t.Set("discarded", s.discarded)
	}
	plane.Path("triangle", nil, false, nil)
	s.find(p, far, first)
	s.find(far, q, second)
	t.Exit()
}

// quickhull returns the corners of the convex hull, counter-clockwise from the leftmost point. The points must be distinct.
func quickhull(plane *algoviz.Plane, t *algoviz.Tracer, points []int) []int {
	// The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
	a := points[0]
	b := points[0]
	for _, p := range points {
		if plane.X(p) < plane.X(a) || (plane.X(p) == plane.X(a) && plane.Y(p) < plane.Y(a)) {
			a = p
		}
		if plane.X(p) > plane.X(b) || (plane.X(p) == plane.X(b) && plane.Y(p) > plane.Y(b)) {
			b = p
		}
	}
	s := &search{plane: plane, t: t}
	s.hull = append(s.hull, a)
	plane.Mark(a, "done")
	if b != a {
		s.hull = append(s.hull, b)
		plane.Mark(b, "done")
		plane.Path("hull", corners(plane, s.hull), true, "active")
		// The line from a to b splits the rest: below it, then above it on the way back.
		below := rightOf(plane, a, b, points)
		above := rightOf(plane, b, a, points)
		var between []int
		for _, r := range points {
			if r != a && r != b && !slices.Contains(below, r) && !slices.Contains(above, r) {
				between = append(between, r)
			}
		}
		if len(between) > 0 {
			plane.MarkAll(between, "rejected") // on the line itself, between two corners
			s.discarded = len(between)
			t.Set("discarded", s.discarded)
		}
		s.find(a, b, below)
		s.find(b, a, above)
		plane.Path("dividing line", nil, false, nil)
	}
	plane.Path("hull", corners(plane, s.hull), true, "done")
	t.Set("corners", len(s.hull))
	return s.hull
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var points []int
	for _, point := range input.Get("points").Items() {
		points = append(points, plane.AddPoint(point.At(0).Float(), point.At(1).Float(), name(len(points)), "dot"))
	}
	quickhull(plane, t, points)
}
