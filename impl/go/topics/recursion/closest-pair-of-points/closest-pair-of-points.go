// Closest pair of points by divide and conquer: split with a line, solve each side, check a strip.
package closestpairofpoints

import (
	"cmp"
	"math"
	"slices"
	"strconv"

	"algoviz"
)

// search finds the two points of a plane that are nearest to each other.
//
// The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
// Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
// so no square root is needed to compare them.
type search struct {
	plane  *algoviz.Plane
	t      *algoviz.Tracer
	best   float64 // the smallest squared distance measured so far
	first  int     // the two points that are that far apart
	second int
}

func newSearch(plane *algoviz.Plane, t *algoviz.Tracer) *search {
	return &search{plane: plane, t: t, best: math.Inf(1), first: -1, second: -1}
}

// squareRoot is a square root by Newton's iteration, used only to draw the strip at its true
// width. The search itself never needs one. It is written out, with a fixed number of steps, so
// that all four languages of this site compute exactly the same number.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for step := 0; step < 40; step++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// mergeByY merges two lists of points that are each in order of y, as merge sort does.
func (s *search) mergeByY(low, high []int) []int {
	var merged []int
	i := 0
	j := 0
	for i < len(low) && j < len(high) {
		if s.plane.Y(high[j]) < s.plane.Y(low[i]) {
			merged = append(merged, high[j])
			j++
		} else {
			merged = append(merged, low[i])
			i++
		}
	}
	merged = append(merged, low[i:]...)
	merged = append(merged, high[j:]...)
	return merged
}

// measure measures one pair, and remembers it if it is the closest so far.
func (s *search) measure(a, b int) {
	plane := s.plane
	plane.Pair(a, b)
	dx := plane.X(b) - plane.X(a)
	dy := plane.Y(b) - plane.Y(a)
	squared := dx*dx + dy*dy
	if squared < s.best {
		s.best = squared
		s.first = a
		s.second = b
		from := [2]float64{plane.X(a), plane.Y(a)}
		to := [2]float64{plane.X(b), plane.Y(b)}
		plane.Path("closest pair", [][2]float64{from, to}, false, "path")
		s.t.Set("best squared distance", squared)
	}
}

// drawLine shows the vertical line that divides the slab being solved.
func (s *search) drawLine(x float64) {
	bottom := [2]float64{x, s.plane.YMin()}
	top := [2]float64{x, s.plane.YMax()}
	s.plane.Path("dividing line", [][2]float64{bottom, top}, false, "pivot")
}

// drawStrip shows the strip around the dividing line as a box from the bottom of the plane to the top.
func (s *search) drawStrip(west, east float64) {
	low := s.plane.YMin()
	high := s.plane.YMax()
	box := [][2]float64{{west, low}, {east, low}, {east, high}, {west, high}}
	s.plane.Path("strip", box, true, "frontier")
}

// solve finds the closest pair among points lo..hi. Returns those points in order of y.
func (s *search) solve(lo, hi int) []int {
	plane, t := s.plane, s.t
	t.Enter("closest", "lo", lo, "hi", hi)
	if hi-lo < 3 {
		// Two or three points: measure every pair.
		for a := lo; a <= hi; a++ {
			for b := a + 1; b <= hi; b++ {
				s.measure(a, b)
			}
		}
		var few []int
		for p := lo; p <= hi; p++ {
			few = append(few, p)
		}
		slices.SortStableFunc(few, func(a, b int) int { return cmp.Compare(plane.Y(a), plane.Y(b)) })
		t.Exit()
		return few
	}

	// Divide: a vertical line between the two middle points.
	mid := (lo + hi) / 2
	line := (plane.X(mid) + plane.X(mid+1)) / 2.0
	s.drawLine(line)
	left := s.solve(lo, mid)
	right := s.solve(mid+1, hi)
	byY := s.mergeByY(left, right)

	// Combine: a closer pair with one point on each side lies within the best distance of the line.
	s.drawLine(line)
	reach := squareRoot(s.best)
	s.drawStrip(max(line-reach, plane.X(lo)), min(line+reach, plane.X(hi)))
	var strip []int
	for _, p := range byY {
		if (plane.X(p)-line)*(plane.X(p)-line) < s.best {
			strip = append(strip, p)
		}
	}
	if len(strip) >= 2 {
		plane.MarkAll(strip, "active")
		for i := range strip {
			// Going up the strip, stop at the first point too far above: the rest are farther still.
			for j := i + 1; j < len(strip); j++ {
				rise := plane.Y(strip[j]) - plane.Y(strip[i])
				if rise*rise >= s.best {
					break
				}
				s.measure(strip[i], strip[j])
			}
		}
		plane.MarkAll(strip, "idle")
	}
	t.Exit()
	return byY
}

// closestPair returns the closest two of the points 0..count-1, which must be numbered from left to right.
func closestPair(plane *algoviz.Plane, t *algoviz.Tracer, count int) (int, int) {
	s := newSearch(plane, t)
	if count >= 2 {
		s.solve(0, count-1)
		plane.Path("dividing line", nil, false, nil)
		plane.Path("strip", nil, false, nil)
		plane.Mark(s.first, "path")
		plane.Mark(s.second, "path")
	}
	return s.first, s.second
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	// Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
	var points [][2]float64
	for _, point := range input.Get("points").Items() {
		points = append(points, [2]float64{point.At(0).Float(), point.At(1).Float()})
	}
	slices.SortStableFunc(points, func(p, q [2]float64) int {
		if c := cmp.Compare(p[0], q[0]); c != 0 {
			return c
		}
		return cmp.Compare(p[1], q[1])
	})
	for i := range points {
		plane.AddPoint(points[i][0], points[i][1], strconv.Itoa(i), "dot")
	}
	t.Note("Points are numbered left to right. Distances are compared squared, so no square root is needed")
	closestPair(plane, t, len(points))
}
