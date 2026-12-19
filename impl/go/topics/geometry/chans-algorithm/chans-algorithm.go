// Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.
//
// Guess that the hull has at most m corners. Split the points into groups of m, find each group's
// hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
// the next corner is the best of one tangent per small hull, and each tangent is found by binary
// search. If m wrapping steps do not get back to the start, the guess was too small: square it.
package chansalgorithm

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

// cross is twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line.
func cross(plane *algoviz.Plane, o, a, b int) float64 {
	ax := plane.X(a) - plane.X(o)
	ay := plane.Y(a) - plane.Y(o)
	bx := plane.X(b) - plane.X(o)
	by := plane.Y(b) - plane.Y(o)
	return ax*by - ay*bx
}

func distance2(plane *algoviz.Plane, a, b int) float64 {
	dx := plane.X(b) - plane.X(a)
	dy := plane.Y(b) - plane.Y(a)
	return dx*dx + dy*dy
}

// lowest is the lowest point, the leftmost of those if several are equally low. It is always a corner.
func lowest(plane *algoviz.Plane, points []int) int {
	best := points[0]
	for k := 1; k < len(points); k++ {
		p := points[k]
		if plane.Y(p) < plane.Y(best) || (plane.Y(p) == plane.Y(best) && plane.X(p) < plane.X(best)) {
			best = p
		}
	}
	return best
}

// grahamScan returns the corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan).
func grahamScan(plane *algoviz.Plane, points []int) []int {
	pivot := lowest(plane, points)
	var rest []int
	for _, p := range points {
		if p != pivot {
			rest = append(rest, p)
		}
	}
	slices.SortStableFunc(rest, func(a, b int) int {
		turn := cross(plane, pivot, a, b)
		if turn != 0 {
			if turn > 0 {
				return -1
			}
			return 1
		}
		near := distance2(plane, pivot, a)
		far := distance2(plane, pivot, b)
		if near != far {
			if near < far {
				return -1
			}
			return 1
		}
		return cmp.Compare(a, b)
	})
	hull := []int{pivot}
	for _, p := range rest {
		for len(hull) >= 2 && cross(plane, hull[len(hull)-2], hull[len(hull)-1], p) <= 0 {
			hull = hull[:len(hull)-1]
		}
		hull = append(hull, p)
	}
	return hull
}

// better tells whether, seen from p, a is a better next corner than b. It is if b lies to its left, or in line
// but nearer.
func better(plane *algoviz.Plane, p, a, b int) bool {
	turn := cross(plane, p, a, b)
	return turn > 0 || (turn == 0 && distance2(plane, p, a) > distance2(plane, p, b))
}

func falls(plane *algoviz.Plane, hull []int, p, i int) bool {
	return better(plane, p, hull[(i+1)%len(hull)], hull[i])
}

// tangent is the corner q of a small hull with the whole hull to the left of p -> q, by binary search.
//
// Walking round the hull, the corners get better (seen from p) up to the tangent and then
// worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
// whether i beats corner 0, says on which side of the tangent i lies.
func tangent(plane *algoviz.Plane, hull []int, p int) int {
	n := len(hull)
	at := slices.Index(hull, p)
	if at >= 0 { // p is a corner of this hull: the next corner round is the tangent
		return hull[(at+1)%n]
	}
	startsFalling := falls(plane, hull, p, 0)
	lo := 1 // find the first corner from 1 on that is at or past the tangent; n stands for corner 0
	hi := n
	for lo < hi {
		mid := (lo + hi) / 2
		plane.Pair(p, hull[mid])
		var past bool
		if startsFalling {
			past = !falls(plane, hull, p, mid) || !better(plane, p, hull[mid], hull[0])
		} else {
			past = !falls(plane, hull, p, mid) && better(plane, p, hull[mid], hull[0])
		}
		if past {
			hi = mid
		} else {
			lo = mid + 1
		}
	}
	return hull[lo%n]
}

func positions(plane *algoviz.Plane, points []int) [][2]float64 {
	var out [][2]float64
	for _, p := range points {
		out = append(out, [2]float64{plane.X(p), plane.Y(p)})
	}
	return out
}

// chansAlgorithm returns the corners of the convex hull, counter-clockwise from the lowest point.
func chansAlgorithm(plane *algoviz.Plane, t *algoviz.Tracer, points []int) []int {
	n := len(points)
	start := lowest(plane, points)
	m := 4
	attempt := 1
	for {
		m = min(m, n)
		t.Set("attempt", attempt)
		t.Set("m", m)
		// Split into groups of m points, in input order, and find the hull of each group.
		var groups [][]int
		for k := 0; k < n; k += m {
			groups = append(groups, slices.Clone(points[k:min(k+m, n)]))
		}
		var hulls [][]int
		plane.MarkAll(points, "idle")
		for g := 0; g < len(groups); g++ {
			group := groups[g]
			for _, p := range group {
				plane.Group(p, g)
			}
			hull := grahamScan(plane, group)
			hulls = append(hulls, hull)
			plane.Path("group "+strconv.Itoa(g), positions(plane, hull), true, nil)
			var inside []int
			for _, p := range group {
				if !slices.Contains(hull, p) {
					inside = append(inside, p)
				}
			}
			if len(inside) > 0 {
				plane.MarkAll(inside, "rejected")
			}
		}

		// Wrap: at most m steps, each taking the best of one tangent per small hull.
		wrap := []int{start}
		plane.Mark(start, "path")
		plane.Path("wrap", positions(plane, []int{start}), false, "active")
		for step := 0; step < m; step++ {
			here := wrap[len(wrap)-1]
			var candidates []int
			for _, hull := range hulls {
				candidates = append(candidates, tangent(plane, hull, here))
			}
			var others []int
			for _, q := range candidates {
				if !slices.Contains(wrap, q) {
					others = append(others, q)
				}
			}
			if len(others) > 0 {
				plane.MarkAll(others, "frontier")
			}
			best := candidates[0]
			for k := 1; k < len(candidates); k++ {
				if better(plane, here, candidates[k], best) {
					best = candidates[k]
				}
			}
			if len(others) > 0 {
				plane.MarkAll(others, "idle")
			}
			if best == start {
				for g := 0; g < len(groups); g++ {
					plane.Path("group "+strconv.Itoa(g), nil, false, nil)
				}
				plane.Path("wrap", nil, false, nil)
				plane.Path("hull", positions(plane, wrap), true, "done")
				t.Set("corners", len(wrap))
				return wrap
			}
			wrap = append(wrap, best)
			plane.Mark(best, "path")
			plane.Extend("wrap", plane.X(best), plane.Y(best))
		}

		t.Note(strconv.Itoa(m) + " steps and the wrap is still open: the hull has more than " + strconv.Itoa(m) + " corners")
		for g := 0; g < len(groups); g++ {
			plane.Path("group "+strconv.Itoa(g), nil, false, nil)
		}
		m = m * m
		attempt++
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Inside its group's hull")
	t.Legend("frontier", "Tangent from a group")
	t.Legend("path", "Corner found")
	t.Legend("active", "Wrap so far")
	t.Legend("done", "Convex hull")
	plane := t.Plane("plane", input.Get("plane"))
	var points []int
	for i, point := range input.Get("points").Items() {
		points = append(points, plane.AddPoint(point.At(0).Float(), point.At(1).Float(), name(i), "dot"))
	}
	chansAlgorithm(plane, t, points)
}
