// De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.
//
// For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
// point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
// again with the new points, and again, until one point is left: it is the curve's point at t.
package decasteljau

import (
	"strconv"

	"algoviz"
)

// levels is the colour of each level of the construction.
var levels = []string{"frontier", "active", "pivot", "visited", "target"}

// letters names each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B.
const letters = "QRSTUVWXYZ"

// lerp is the number a fraction t of the way from a to b.
func lerp(a, b, t float64) float64 {
	return (1-t)*a + t*b
}

func positions(plane *algoviz.Plane, points []int) [][2]float64 {
	var out [][2]float64
	for _, p := range points {
		out = append(out, [2]float64{plane.X(p), plane.Y(p)})
	}
	return out
}

// deCasteljau is the curve's point at t, drawing the construction: each level of interpolated points and the lines
// through them.
func deCasteljau(plane *algoviz.Plane, tValue float64, control []int) [2]float64 {
	level := control
	var made []int
	depth := 0
	for len(level) > 1 {
		depth++
		var below []int
		for i := 0; i+1 < len(level); i++ {
			plane.Pair(level[i], level[i+1])
			x := lerp(plane.X(level[i]), plane.X(level[i+1]), tValue)
			y := lerp(plane.Y(level[i]), plane.Y(level[i+1]), tValue)
			if len(level) == 2 {
				below = append(below, plane.AddPoint(x, y, "B", "diamond"))
			} else {
				letter := (depth - 1) % len(letters)
				below = append(below, plane.AddPoint(x, y, letters[letter:letter+1]+strconv.Itoa(i), "dot"))
			}
		}
		made = append(made, below...)
		if len(below) > 1 {
			state := levels[(depth-1)%len(levels)]
			plane.MarkAll(below, state)
			plane.Path("level "+strconv.Itoa(depth), positions(plane, below), false, state)
		}
		level = below
	}
	point := level[0]
	plane.Mark(point, "path")
	x := plane.X(point)
	y := plane.Y(point)
	// Clear the construction away before the next t.
	plane.RemoveAll(made)
	for d := 1; d < depth; d++ {
		plane.Path("level "+strconv.Itoa(d), nil, false, nil)
	}
	return [2]float64{x, y}
}

// traceCurve draws the curve at t = 0, 1/steps, 2/steps, ..., 1.
func traceCurve(plane *algoviz.Plane, t *algoviz.Tracer, control []int, steps int) [][2]float64 {
	var curve [][2]float64
	for k := 0; k <= steps; k++ {
		tValue := float64(k) / float64(steps)
		t.Set("t", tValue)
		point := deCasteljau(plane, tValue, control)
		curve = append(curve, point)
		if k == 0 {
			plane.Path("curve", curve, false, "done")
		} else {
			plane.Extend("curve", point[0], point[1])
		}
	}
	return curve
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("tree", "Control polygon")
	t.Legend("frontier", "Level 1")
	t.Legend("active", "Level 2")
	t.Legend("pivot", "Level 3")
	t.Legend("visited", "Level 4")
	t.Legend("path", "Point on the curve")
	t.Legend("done", "Curve")
	plane := t.Plane("plane", input.Get("plane"))
	var control []int
	for _, point := range input.Get("points").Items() {
		control = append(control, plane.AddPoint(point.At(0).Float(), point.At(1).Float(), "P"+strconv.Itoa(len(control)), "dot"))
	}
	plane.Path("control polygon", positions(plane, control), false, "tree")
	traceCurve(plane, t, control, input.Get("steps").Int())
}
