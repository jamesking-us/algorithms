// Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many
// land inside a quarter circle.
package montecarloestimation

import (
	"algoviz"
	"algoviz/fmath"
)

// quarterCircle returns points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it.
func quarterCircle(segments int) [][2]float64 {
	var arc [][2]float64
	for k := 0; k <= segments; k++ {
		angle := fmath.Pi / 2 * float64(k) / float64(segments)
		arc = append(arc, [2]float64{fmath.Cos(angle), fmath.Sin(angle)})
	}
	return arc
}

// estimatePi returns an estimate of pi from count random points in the unit square. The quarter
// circle covers pi/4 of the square, so that is the share of points expected inside it.
func estimatePi(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, count int, prng *algoviz.Prng) float64 {
	inside := 0
	estimate := 0.0
	for thrown := 1; thrown <= count; thrown++ {
		x := prng.NextDouble()
		y := prng.NextDouble()
		point := plane.Add(x, y)
		if x*x+y*y <= 1.0 {
			inside++
			plane.Group(point, 0)
		} else {
			plane.Group(point, 1)
		}
		estimate = 4.0 * float64(inside) / float64(thrown)
		chart.Add("estimate", float64(thrown), estimate)
	}
	t.Set("points", count)
	t.Set("inside", inside)
	t.Set("estimate", estimate)
	return estimate
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	points := input.Get("points").Int()
	plane := t.Plane("square", input.Get("plane"))
	plane.Path("quarter circle", quarterCircle(32), false, nil)
	chart := t.Plot("running estimate", []string{"estimate", "pi"}, "points", "estimate")
	chart.Add("pi", 0, fmath.Pi) // the true value, drawn as a level line to compare against
	chart.Add("pi", float64(points), fmath.Pi)
	estimatePi(plane, chart, t, points, algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
