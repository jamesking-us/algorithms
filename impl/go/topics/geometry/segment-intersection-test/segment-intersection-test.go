// Do two line segments intersect? Four orientation tests, and a special case for points on one line.
package segmentintersectiontest

import (
	"math"
	"strconv"

	"algoviz"
)

// orientation tells which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.
// It is the sign of a cross product: twice the signed area of the triangle a, b, c.
func orientation(plane *algoviz.Plane, t *algoviz.Tracer, triple string, a, b, c int) int {
	plane.Pair(b, c)
	abx := plane.X(b) - plane.X(a)
	aby := plane.Y(b) - plane.Y(a)
	acx := plane.X(c) - plane.X(a)
	acy := plane.Y(c) - plane.Y(a)
	turn := abx*acy - aby*acx
	sign := 0
	if turn > 0 {
		sign = 1
	} else if turn < 0 {
		sign = -1
	}
	switch {
	case sign > 0:
		t.Set(triple, "left turn")
	case sign < 0:
		t.Set(triple, "right turn")
	default:
		t.Set(triple, "collinear")
	}
	return sign
}

// onSegment tells, given that c is on the line through a and b, whether it is on the segment, between a and b.
func onSegment(plane *algoviz.Plane, a, b, c int) bool {
	x := plane.X(c)
	y := plane.Y(c)
	withinX := math.Min(plane.X(a), plane.X(b)) <= x && x <= math.Max(plane.X(a), plane.X(b))
	withinY := math.Min(plane.Y(a), plane.Y(b)) <= y && y <= math.Max(plane.Y(a), plane.Y(b))
	return withinX && withinY
}

// segmentsIntersect tells whether the segments pq and rs have at least one point in common.
func segmentsIntersect(plane *algoviz.Plane, t *algoviz.Tracer, p, q, r, s int) bool {
	pqr := orientation(plane, t, "PQR", p, q, r)
	pqs := orientation(plane, t, "PQS", p, q, s)
	rsp := orientation(plane, t, "RSP", r, s, p)
	rsq := orientation(plane, t, "RSQ", r, s, q)

	// The general case: each segment has its two ends strictly on opposite sides of the other's line.
	if pqr*pqs < 0 && rsp*rsq < 0 {
		t.Note("R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross")
		return true
	}
	// The special cases: an end on the other segment's line counts only if it is on the segment itself.
	if pqr == 0 && onSegment(plane, p, q, r) {
		t.Note("R is on the line PQ and between P and Q: the segments intersect")
		return true
	}
	if pqs == 0 && onSegment(plane, p, q, s) {
		t.Note("S is on the line PQ and between P and Q: the segments intersect")
		return true
	}
	if rsp == 0 && onSegment(plane, r, s, p) {
		t.Note("P is on the line RS and between R and S: the segments intersect")
		return true
	}
	if rsq == 0 && onSegment(plane, r, s, q) {
		t.Note("Q is on the line RS and between R and S: the segments intersect")
		return true
	}
	t.Note("Neither segment crosses the other or has an end on it: the segments do not intersect")
	return false
}

// segment is the two ends of the segment from a to b, for drawing it.
func segment(plane *algoviz.Plane, a, b int) [][2]float64 {
	return [][2]float64{{plane.X(a), plane.Y(a)}, {plane.X(b), plane.Y(b)}}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	number := 0
	for _, pair := range input.Get("pairs").Items() {
		number++
		t.Set("case", pair.Get("case").Str())
		ends := pair.Get("points")
		p := plane.AddPoint(ends.At(0).At(0).Float(), ends.At(0).At(1).Float(), "P", "dot")
		q := plane.AddPoint(ends.At(1).At(0).Float(), ends.At(1).At(1).Float(), "Q", "dot")
		r := plane.AddPoint(ends.At(2).At(0).Float(), ends.At(2).At(1).Float(), "R", "dot")
		s := plane.AddPoint(ends.At(3).At(0).Float(), ends.At(3).At(1).Float(), "S", "dot")
		first := segment(plane, p, q)
		second := segment(plane, r, s)
		plane.Path("segment PQ of pair "+strconv.Itoa(number), first, false, nil)
		plane.Path("segment RS of pair "+strconv.Itoa(number), second, false, nil)
		verdict := "rejected"
		if segmentsIntersect(plane, t, p, q, r, s) {
			verdict = "done"
		}
		plane.Path("segment PQ of pair "+strconv.Itoa(number), first, false, verdict)
		plane.Path("segment RS of pair "+strconv.Itoa(number), second, false, verdict)
	}
}
