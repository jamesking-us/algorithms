// Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
// axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).
//
// Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
// edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
// are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
// GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
// when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
// point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
// a support point fails to get past it.
package collisiondetection

import (
	"cmp"
	"math"
	"slices"
	"strconv"

	"algoviz"
)

const maxSteps = 32 // GJK never needs this many steps on the shapes here

type point = [2]float64

// squareRoot is Newton's method from above: each step lands nearer the root, until it stops getting smaller.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	r := 1.0
	if x > 1.0 {
		r = x
	}
	for {
		next := 0.5 * (r + x/r)
		if next >= r {
			return r
		}
		r = next
	}
}

func dot(a, b point) float64 {
	return a[0]*b[0] + a[1]*b[1]
}

func cross(a, b point) float64 {
	return a[0]*b[1] - a[1]*b[0]
}

func pt(x, y float64) point {
	return point{x, y}
}

// decimal writes the number to two decimal places, the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Abs(value)*100.0 + 0.5)
	text := strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths%100/10) + strconv.Itoa(hundredths%10)
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// box is the axis-aligned bounding box: least x, least y, greatest x, greatest y.
func box(poly []point) [4]float64 {
	out := [4]float64{poly[0][0], poly[0][1], poly[0][0], poly[0][1]}
	for _, p := range poly {
		out[0] = min(out[0], p[0])
		out[1] = min(out[1], p[1])
		out[2] = max(out[2], p[0])
		out[3] = max(out[3], p[1])
	}
	return out
}

// projection is the interval the polygon covers along the axis, in units of the axis's length squared.
func projection(poly []point, axis point) (float64, float64) {
	lo := dot(poly[0], axis)
	hi := lo
	for k := 1; k < len(poly); k++ {
		d := dot(poly[k], axis)
		lo = min(lo, d)
		hi = max(hi, d)
	}
	return lo, hi
}

// sat projects both polygons onto every edge normal. Returns false on finding a gap, or else the shortest
// vector that pushes B out of A (zero length when they only touch).
func sat(a, b []point, shapes *algoviz.Plane, axes *algoviz.Grid, reach float64, t *algoviz.Tracer) (point, bool) {
	var best point
	found := false
	bestRow := -1
	least := 0.0 // the shortest push found so far
	owners := []string{"A", "B"}
	for o := 0; o < 2; o++ {
		owner := owners[o]
		poly := b
		if o == 0 {
			poly = a
		}
		for i := range poly {
			p := poly[i]
			q := poly[(i+1)%len(poly)]
			axis := point{q[1] - p[1], p[0] - q[0]} // the outward normal of edge p -> q
			length2 := dot(axis, axis)
			unit := squareRoot(length2)
			aLo, aHi := projection(a, axis)
			bLo, bHi := projection(b, axis)
			// Distances along the axis are the projections divided by the axis's length.
			name := owner + strconv.Itoa(i+1)
			row := axes.AddRow(name)
			axes.SetReal(row, 0, aLo/unit)
			axes.SetReal(row, 1, aHi/unit)
			axes.SetReal(row, 2, bLo/unit)
			axes.SetReal(row, 3, bHi/unit)
			// The axis through the origin, across the plane, with each projection drawn along it.
			stretch := reach / unit
			shapes.Path("axis", []point{pt(-axis[0]*stretch, -axis[1]*stretch), pt(axis[0]*stretch, axis[1]*stretch)},
				false, nil)
			shapes.Path("A on axis", []point{pt(axis[0]*aLo/length2, axis[1]*aLo/length2),
				pt(axis[0]*aHi/length2, axis[1]*aHi/length2)}, false, "frontier")
			shapes.Path("B on axis", []point{pt(axis[0]*bLo/length2, axis[1]*bLo/length2),
				pt(axis[0]*bHi/length2, axis[1]*bHi/length2)}, false, "tree")
			// B can leave by moving along the axis either way; the shorter way is the overlap.
			forward := aHi - bLo
			backward := bHi - aLo
			overlap := min(forward, backward)
			if overlap < 0.0 {
				axes.SetText(row, 4, "gap")
				axes.Mark(row, 4, "rejected")
				t.Note("Axis " + name + " shows a gap: a line along edge " + name + " separates the shapes")
				return point{}, false
			}
			depth := overlap / unit
			axes.SetReal(row, 4, depth)
			if !found || depth < least {
				if bestRow >= 0 {
					axes.Mark(bestRow, 4, "idle")
				}
				least = depth
				bestRow = row
				axes.Mark(row, 4, "path")
				sign := -1.0
				if forward <= backward {
					sign = 1.0
				}
				best = pt(sign*axis[0]*overlap/length2, sign*axis[1]*overlap/length2)
				found = true
			}
		}
	}
	shapes.Path("axis", nil, false, nil)
	shapes.Path("A on axis", nil, false, nil)
	shapes.Path("B on axis", nil, false, nil)
	return best, found
}

// support is the vertex furthest in direction d; ties go to the earlier vertex.
func support(poly []point, d point) point {
	best := poly[0]
	for k := 1; k < len(poly); k++ {
		if dot(poly[k], d) > dot(best, d) {
			best = poly[k]
		}
	}
	return best
}

func minkowski(a, b []point, d point) point {
	p := support(a, d)
	q := support(b, pt(-d[0], -d[1]))
	return pt(p[0]-q[0], p[1]-q[1])
}

func whole(x float64) string {
	if x >= 0.0 {
		return strconv.Itoa(int(x))
	}
	return "-" + strconv.Itoa(int(-x))
}

func pointText(p point) string {
	return "(" + whole(p[0]) + ", " + whole(p[1]) + ")"
}

// gjk says whether the closed polygons meet: does A - B contain the origin? The second result is false
// if it gives up after maxSteps.
func gjk(a, b []point, diff *algoviz.Plane, t *algoviz.Tracer) (bool, bool) {
	d := pt(1.0, 0.0)
	simplex := []point{minkowski(a, b, d)}
	diff.Path("simplex", simplex, false, "active")
	if simplex[0][0] == 0.0 && simplex[0][1] == 0.0 {
		return true, true
	}
	d = pt(-simplex[0][0], -simplex[0][1])
	for step := 0; step < maxSteps; step++ {
		last := simplex[len(simplex)-1]
		diff.Path("direction", []point{last, pt(last[0]+d[0]*0.5, last[1]+d[1]*0.5)}, false, "frontier")
		p := minkowski(a, b, d)
		t.Set("support", pointText(p))
		if dot(p, d) < 0.0 {
			diff.Path("direction", nil, false, nil)
			t.Note("The furthest point of A - B in that direction stops short of the origin: the shapes are apart")
			return false, true
		}
		simplex = append(simplex, p)
		diff.Path("simplex", simplex, len(simplex) == 3, "active")
		if len(simplex) == 2 {
			q := simplex[0]
			newest := simplex[1]
			edge := pt(q[0]-newest[0], q[1]-newest[1])
			toOrigin := pt(-newest[0], -newest[1])
			turn := cross(edge, toOrigin)
			if turn == 0.0 { // the origin is on the line through the two points, and between them
				diff.Path("direction", nil, false, nil)
				t.Note("The origin lies on the segment between the two points: A - B reaches it, so the shapes meet")
				return true, true
			}
			if turn > 0.0 {
				d = pt(-edge[1], edge[0])
			} else {
				d = pt(edge[1], -edge[0])
			}
		} else {
			c := simplex[0]
			q := simplex[1]
			newest := simplex[2]
			toOrigin := pt(-newest[0], -newest[1])
			ab := pt(q[0]-newest[0], q[1]-newest[1])
			ac := pt(c[0]-newest[0], c[1]-newest[1])
			abOut := pt(ab[1], -ab[0]) // away from c
			if cross(ab, ac) < 0.0 {
				abOut = pt(-ab[1], ab[0])
			}
			acOut := pt(ac[1], -ac[0]) // away from q
			if cross(ac, ab) < 0.0 {
				acOut = pt(-ac[1], ac[0])
			}
			if dot(abOut, toOrigin) > 0.0 {
				simplex = []point{q, newest}
				d = abOut
			} else if dot(acOut, toOrigin) > 0.0 {
				simplex = []point{c, newest}
				d = acOut
			} else {
				diff.Path("direction", nil, false, nil)
				t.Note("The triangle holds the origin: A - B contains it, so the shapes meet")
				return true, true
			}
			diff.Path("simplex", simplex, false, "active")
		}
	}
	return false, false
}

func turnsLeft(chain []point, p point) bool {
	a := chain[len(chain)-2]
	b := chain[len(chain)-1]
	return cross(pt(b[0]-a[0], b[1]-a[1]), pt(p[0]-a[0], p[1]-a[1])) > 0.0
}

// hull is the convex hull, counterclockwise (Andrew's monotone chain).
func hull(points []point) []point {
	sorted := slices.Clone(points)
	slices.SortStableFunc(sorted, func(p, q point) int {
		if c := cmp.Compare(p[0], q[0]); c != 0 {
			return c
		}
		return cmp.Compare(p[1], q[1])
	})
	var pts []point
	for _, p := range sorted {
		if len(pts) == 0 || pts[len(pts)-1][0] != p[0] || pts[len(pts)-1][1] != p[1] {
			pts = append(pts, p)
		}
	}
	if len(pts) < 3 {
		return pts
	}
	var lower []point
	for _, p := range pts {
		for len(lower) >= 2 && !turnsLeft(lower, p) {
			lower = lower[:len(lower)-1]
		}
		lower = append(lower, p)
	}
	var upper []point
	for k := len(pts) - 1; k >= 0; k-- {
		for len(upper) >= 2 && !turnsLeft(upper, pts[k]) {
			upper = upper[:len(upper)-1]
		}
		upper = append(upper, pts[k])
	}
	out := slices.Clone(lower[:len(lower)-1])
	return append(out, upper[:len(upper)-1]...)
}

// bounds is a square view around the points and the origin, with a margin.
func bounds(points []point) [2]float64 {
	lo := 0.0
	hi := 0.0
	for _, p := range points {
		lo = min(lo, min(p[0], p[1]))
		hi = max(hi, max(p[0], p[1]))
	}
	return [2]float64{lo - 2.0, hi + 2.0}
}

func formatReal(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

func square(span [2]float64) algoviz.JSON {
	return algoviz.MustParseJSON("{\"x_min\":" + formatReal(span[0]) + ",\"x_max\":" + formatReal(span[1]) +
		",\"y_min\":" + formatReal(span[0]) + ",\"y_max\":" + formatReal(span[1]) + "}")
}

func read(list algoviz.JSON) []point {
	var out []point
	for _, p := range list.Items() {
		out = append(out, pt(p.At(0).Float(), p.At(1).Float()))
	}
	return out
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "A")
	t.Legend("tree", "B")
	t.Legend("active", "Simplex")
	t.Legend("path", "Push-out")
	a := read(input.Get("a"))
	b := read(input.Get("b"))
	both := append(slices.Clone(a), b...)
	span := bounds(both)
	shapes := t.Plane("shapes", square(span))
	shapes.FilledPath("A", a, "frontier")
	shapes.FilledPath("B", b, "tree")

	// Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
	ba := box(a)
	bb := box(b)
	shapes.Path("box A", []point{pt(ba[0], ba[1]), pt(ba[2], ba[1]), pt(ba[2], ba[3]), pt(ba[0], ba[3])}, true, "frontier")
	shapes.Path("box B", []point{pt(bb[0], bb[1]), pt(bb[2], bb[1]), pt(bb[2], bb[3]), pt(bb[0], bb[3])}, true, "tree")
	if ba[2] < bb[0] || bb[2] < ba[0] || ba[3] < bb[1] || bb[3] < ba[1] {
		t.Note("The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed")
		return
	}
	t.Note("The bounding boxes overlap, so look closer")

	axes := t.Table("axes", []string{}, []string{"A from", "A to", "B from", "B to", "overlap"})
	push, collide := sat(a, b, shapes, axes, span[1]-span[0], t)
	if collide {
		length2 := dot(push, push)
		if length2 == 0.0 {
			t.Note("Every axis overlaps, the least by nothing: the shapes touch")
		} else {
			var moved []point
			for _, p := range b {
				moved = append(moved, pt(p[0]+push[0], p[1]+push[1]))
			}
			shapes.Path("push-out", []point{pt(0.0, 0.0), push}, false, "path")
			shapes.Path("B pushed out", moved, true, "path")
			t.Note("Every axis overlaps: they collide. Pushing B by (" + decimal(push[0]) + ", " + decimal(push[1]) +
				"), " + decimal(squareRoot(length2)) + " long, separates them")
		}
	}

	var all []point
	for _, p := range a {
		for _, q := range b {
			all = append(all, pt(p[0]-q[0], p[1]-q[1]))
		}
	}
	differences := hull(all)
	diff := t.Plane("A - B", square(bounds(differences)))
	diff.FilledPath("A - B", differences, "visited")
	origin := diff.AddPoint(0.0, 0.0, "origin", "diamond")
	diff.Mark(origin, "target")
	t.Note("GJK: does A - B contain the origin?")
	met, answered := gjk(a, b, diff, t)
	answer := "apart"
	if !answered {
		answer = "no answer"
	} else if met {
		answer = "meet"
	}
	t.Set("GJK", answer)
}
