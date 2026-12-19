// Newton's method: find where a curve crosses zero by following its tangent line, again and again.
package newtonsmethod

import (
	"math"
	"strconv"

	"algoviz"
)

// value is the polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
func value(coefficients []float64, x float64) float64 {
	total := 0.0
	for k := len(coefficients) - 1; k >= 0; k-- {
		total = total*x + coefficients[k]
	}
	return total
}

// slope is the derivative of the polynomial at x: the slope of its tangent line there.
func slope(coefficients []float64, x float64) float64 {
	total := 0.0
	for k := len(coefficients) - 1; k >= 1; k-- {
		total = total*x + float64(k)*coefficients[k]
	}
	return total
}

// newton returns an x where the polynomial is within tolerance of zero, and false if the method
// does not get there.
func newton(coefficients []float64, x, tolerance float64, maxSteps int,
	plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer) (float64, bool) {
	for step := 0; step <= maxSteps; step++ {
		y := value(coefficients, x)
		point := plane.AddPoint(x, y, "x"+strconv.Itoa(step), "dot")
		chart.Add("estimate", float64(step), x)
		t.Set("x", x)
		t.Set("f(x)", y)
		if math.Abs(y) <= tolerance {
			plane.Mark(point, "path")
			return x, true
		}
		if step == maxSteps {
			break
		}
		m := slope(coefficients, x)
		if m == 0.0 {
			t.Note("The tangent here is flat. It never meets the axis, so there is no next estimate.")
			plane.Mark(point, "rejected")
			return 0, false
		}
		nextX := x - y/m // where the tangent line at (x, y) crosses the axis
		plane.Path("tangent", [][2]float64{{x, y}, {nextX, 0.0}}, false, "active")
		x = nextX
	}
	t.Note("Still not at a root after " + strconv.Itoa(maxSteps) + " steps: give up")
	return 0, false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	coefficients := input.Get("coefficients").Floats()
	plane := t.Plane("curve", input.Get("plane"))
	samples := 48
	var curve [][2]float64
	for k := 0; k <= samples; k++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(k)/float64(samples)
		curve = append(curve, [2]float64{x, value(coefficients, x)})
	}
	plane.Path("curve", curve, false, nil)
	plane.Path("axis", [][2]float64{{plane.XMin(), 0.0}, {plane.XMax(), 0.0}}, false, nil)
	chart := t.Plot("estimates", []string{"estimate"}, "step", "x")
	newton(coefficients, input.Get("start").Float(), input.Get("tolerance").Float(),
		input.Get("max_steps").Int(), plane, chart, t)
}
