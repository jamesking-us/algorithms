// Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.
//
// The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
// neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
// How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
// alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.
package catmullromspline

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// states is the colour of the curve drawn for each alpha in turn.
var states = []string{"done", "path", "target"}

// name gives the usual names of the three common choices of alpha.
func name(alpha float64) string {
	switch alpha {
	case 0.0:
		return "uniform"
	case 0.5:
		return "centripetal"
	case 1.0:
		return "chordal"
	}
	return "other"
}

// knotGap is |b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart.
func knotGap(ax, ay, bx, by, alpha float64) float64 {
	dx := bx - ax
	dy := by - ay
	d2 := dx*dx + dy*dy
	if d2 == 0.0 {
		return 1.0
	}
	return fmath.Exp(alpha * fmath.Log(d2) / 2.0)
}

// tangent is the tangent at point i, scaled to a segment whose knot gap is span. It blends the chord
// into i and the chord out of i, each divided by its knot gap. With equal gaps it is (P[i+1] - P[i-1]) / 2.
func tangent(xs, ys, gaps []float64, i int, span float64) [2]float64 {
	g0 := gaps[i-1] // from i-1 to i
	g1 := gaps[i]   // from i to i+1
	tx := (xs[i]-xs[i-1])/g0 - (xs[i+1]-xs[i-1])/(g0+g1) + (xs[i+1]-xs[i])/g1
	ty := (ys[i]-ys[i-1])/g0 - (ys[i+1]-ys[i-1])/(g0+g1) + (ys[i+1]-ys[i])/g1
	return [2]float64{tx * span, ty * span} // per unit of the segment's own parameter, which runs from 0 to 1
}

// hermite is the cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1.
func hermite(p, m, q, n, s float64) float64 {
	s2 := s * s
	s3 := s2 * s
	return (2.0*s3-3.0*s2+1.0)*p + (s3-2.0*s2+s)*m + (-2.0*s3+3.0*s2)*q + (s3-s2)*n
}

// neighbourhood gives the control points steering segment seg: its two ends and their outer neighbours.
func neighbourhood(control []int, seg int) []int {
	var points []int
	for k := max(seg-1, 0); k < min(seg+3, len(control)); k++ {
		points = append(points, control[k])
	}
	return points
}

// catmullRom draws the spline through the control points, steps pieces per segment. Returns the points drawn.
func catmullRom(plane *algoviz.Plane, t *algoviz.Tracer, control []int, alpha float64, steps int,
	curve, state string) [][2]float64 {
	n := len(control)
	// One extra point at each end, the mirror image of the second point, so every segment has four.
	xs := []float64{2.0*plane.X(control[0]) - plane.X(control[1])}
	ys := []float64{2.0*plane.Y(control[0]) - plane.Y(control[1])}
	for _, p := range control {
		xs = append(xs, plane.X(p))
		ys = append(ys, plane.Y(p))
	}
	xs = append(xs, 2.0*plane.X(control[n-1])-plane.X(control[n-2]))
	ys = append(ys, 2.0*plane.Y(control[n-1])-plane.Y(control[n-2]))
	var gaps []float64
	for k := 0; k+1 < len(xs); k++ {
		gaps = append(gaps, knotGap(xs[k], ys[k], xs[k+1], ys[k+1], alpha))
	}

	drawn := [][2]float64{{xs[1], ys[1]}}
	plane.Path(curve, drawn, false, state)
	for seg := 0; seg < n-1; seg++ {
		a := seg + 1 // the segment runs from xs[a] to xs[a + 1]; xs[a - 1] and xs[a + 2] steer it
		t.Set("segment", "P"+strconv.Itoa(seg)+" to P"+strconv.Itoa(seg+1))
		plane.MarkAll(neighbourhood(control, seg), "frontier")
		plane.MarkAll([]int{control[seg], control[seg+1]}, "active")
		m := tangent(xs, ys, gaps, a, gaps[a])
		e := tangent(xs, ys, gaps, a+1, gaps[a])
		// A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
		plane.Path("tangents", [][2]float64{{xs[a] + m[0]/3.0, ys[a] + m[1]/3.0}, {xs[a], ys[a]}}, false, "pivot")
		plane.Path("arriving tangent", [][2]float64{{xs[a+1], ys[a+1]},
			{xs[a+1] - e[0]/3.0, ys[a+1] - e[1]/3.0}}, false, "pivot")
		for k := 1; k <= steps; k++ {
			s := float64(k) / float64(steps)
			x := hermite(xs[a], m[0], xs[a+1], e[0], s)
			y := hermite(ys[a], m[1], ys[a+1], e[1], s)
			drawn = append(drawn, [2]float64{x, y})
			plane.Extend(curve, x, y)
		}
		plane.MarkAll(neighbourhood(control, seg), "idle")
	}
	plane.Path("tangents", nil, false, nil)
	plane.Path("arriving tangent", nil, false, nil)
	return drawn
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("tree", "Control polygon")
	t.Legend("active", "Ends of the segment")
	t.Legend("frontier", "Neighbours that set the tangents")
	t.Legend("pivot", "Tangent handles")
	plane := t.Plane("plane", input.Get("plane"))
	var control []int
	for _, point := range input.Get("points").Items() {
		control = append(control, plane.AddPoint(point.At(0).Float(), point.At(1).Float(), "P"+strconv.Itoa(len(control)), "dot"))
	}
	var polygon [][2]float64
	for _, p := range control {
		polygon = append(polygon, [2]float64{plane.X(p), plane.Y(p)})
	}
	plane.Path("control polygon", polygon, false, "tree")
	alphas := input.Get("alphas").Items()
	for k := range alphas {
		alpha := alphas[k].Float()
		state := states[k%len(states)]
		t.Legend(state, "Curve, "+name(alpha))
		t.Set("alpha", alpha)
		t.Note("The " + name(alpha) + " spline")
		catmullRom(plane, t, control, alpha, input.Get("steps").Int(), name(alpha)+" curve", state)
	}
}
