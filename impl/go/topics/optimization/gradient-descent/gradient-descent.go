// Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat.
package gradientdescent

import (
	"math"

	"algoviz"
)

// bowl is its lowest point (cx, cy) and how steeply it rises along x (a) and along y (b).
type bowl struct {
	cx, cy, a, b float64
}

// value is the function to minimise: zero at the bowl's centre and rising in every direction. Lower is better.
func value(bw bowl, x, y float64) float64 {
	dx := x - bw.cx
	dy := y - bw.cy
	return bw.a*dx*dx + bw.b*dy*dy
}

// gradient is the slope at a position, along x and along y: how fast the value rises. It points uphill.
func gradient(bw bowl, x, y float64) (float64, float64) {
	return 2.0 * bw.a * (x - bw.cx), 2.0 * bw.b * (y - bw.cy)
}

// gradientDescent steps downhill from the start until the slope is below the tolerance or the steps run out.
func gradientDescent(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, bw bowl, start [2]float64,
	rate, tolerance float64, maxSteps int) (float64, float64) {
	x := start[0]
	y := start[1]
	guess := plane.AddPoint(x, y, "guess", "dot")
	plane.Path("trail", [][2]float64{{x, y}}, false, nil)
	chart.Add("value", 0, value(bw, x, y))

	for step := 1; step <= maxSteps; step++ {
		t.Set("step", step)
		plane.Probe(guess)
		gx, gy := gradient(bw, x, y)
		slope := math.Sqrt(gx*gx + gy*gy)
		t.Set("slope", slope)
		if slope < tolerance {
			plane.Mark(guess, "done")
			return x, y
		}

		// Step against the gradient: downhill, and further where the ground is steeper.
		x = x - rate*gx
		y = y - rate*gy
		// A step that would leave the map stops at its edge.
		x = min(max(x, plane.XMin()), plane.XMax())
		y = min(max(y, plane.YMin()), plane.YMax())
		plane.Move(guess, x, y)
		plane.Extend("trail", x, y)
		chart.Add("value", float64(step), value(bw, x, y))
	}

	t.Note("Out of steps, and the ground here is still not flat")
	return x, y
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shape := input.Get("bowl")
	bw := bowl{shape.At(0).Float(), shape.At(1).Float(), shape.At(2).Float(), shape.At(3).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(33, 33, func(x, y float64) float64 { return value(bw, x, y) }, true)
	t.Note("On this landscape lower is better: the aim is the bottom of the bowl")
	chart := t.Plot("value", []string{"value"}, "step", "value")
	start := [2]float64{input.Get("start").At(0).Float(), input.Get("start").At(1).Float()}
	gradientDescent(plane, chart, t, bw, start, input.Get("rate").Float(), input.Get("tolerance").Float(),
		input.Get("max_steps").Int())
}
