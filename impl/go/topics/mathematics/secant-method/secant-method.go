// Secant method: find a root by following the line through the last two estimates to where it crosses zero.
package secantmethod

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// value is the polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
func value(coefficients []float64, x float64) float64 {
	total := 0.0
	for k := len(coefficients) - 1; k >= 0; k-- {
		total = total*x + coefficients[k]
	}
	return total
}

// digits is log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16.
func digits(y float64) float64 {
	return fmath.Log(math.Max(math.Abs(y), 1e-16)) / fmath.Log(10.0)
}

// secant returns an x where the polynomial is within tolerance of zero, or false if the method does not get there.
func secant(coefficients []float64, x0, x1, tolerance float64, maxSteps int, plane *algoviz.Plane, chart *algoviz.Plot,
	t *algoviz.Tracer) (float64, bool) {
	f0 := value(coefficients, x0)
	f1 := value(coefficients, x1)
	older := plane.AddPoint(x0, f0, "x0", "dot")
	newer := plane.AddPoint(x1, f1, "x1", "dot")
	chart.Add("secant", 1, digits(f0))
	chart.Add("secant", 2, digits(f1))
	for step := 2; step < maxSteps+2; step++ {
		if math.Abs(f1) <= tolerance {
			plane.Mark(newer, "path")
			return x1, true
		}
		if f1 == f0 {
			t.Note("The last two points are level: the line through them never meets the axis")
			plane.MarkAll([]int{older, newer}, "rejected")
			return 0, false
		}
		x2 := x1 - f1*(x1-x0)/(f1-f0) // where the line through (x0, f0) and (x1, f1) crosses the axis
		if math.Abs(x2) > 1e6 {
			t.Note("The line through the last two points is nearly level and sends the next estimate far away: give up")
			return 0, false
		}
		plane.Path("secant", [][2]float64{{x0, f0}, {x1, f1}, {x2, 0.0}}, false, "active")
		f2 := value(coefficients, x2)
		plane.Mark(older, "visited")
		older = newer
		newer = plane.AddPoint(x2, f2, "x"+strconv.Itoa(step), "dot")
		chart.Add("secant", float64(step+1), digits(f2))
		t.Set("x", x2)
		t.Set("f(x)", f2)
		x0 = x1
		f0 = f1
		x1 = x2
		f1 = f2
	}
	if math.Abs(f1) <= tolerance {
		plane.Mark(newer, "path")
		return x1, true
	}
	t.Note("Still not at a root after " + strconv.Itoa(maxSteps) + " steps: give up")
	return 0, false
}

// bisection runs bisection on the same function, for comparison: only how close each midpoint is to a root is drawn.
func bisection(coefficients []float64, a, b, tolerance float64, maxSteps int, chart *algoviz.Plot) (float64, bool) {
	fa := value(coefficients, a)
	fb := value(coefficients, b)
	chart.Add("bisection", 1, digits(fa))
	chart.Add("bisection", 2, digits(fb))
	for step := 1; step <= maxSteps; step++ {
		m := a + (b-a)/2
		fm := value(coefficients, m)
		chart.Add("bisection", float64(step+2), digits(fm))
		if math.Abs(fm) <= tolerance {
			return m, true
		}
		if (fa < 0.0) == (fm < 0.0) {
			a = m
			fa = fm
		} else {
			b = m
		}
	}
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
	chart := t.Plot("accuracy", []string{"secant", "bisection"}, "evaluations of f", "log10 |f(x)|")
	x0 := input.Get("x0").Float()
	x1 := input.Get("x1").Float()
	tolerance := input.Get("tolerance").Float()
	secant(coefficients, x0, x1, tolerance, input.Get("max_steps").Int(), plane, chart, t)
	f0 := value(coefficients, x0)
	f1 := value(coefficients, x1)
	if f0 != 0.0 && f1 != 0.0 && (f0 < 0.0) != (f1 < 0.0) {
		t.Note("For comparison, bisection on the same function, starting from the same two points")
		bisection(coefficients, x0, x1, tolerance, input.Get("bisection_steps").Int(), chart)
	} else {
		t.Note("f has the same sign at both starting points, so bisection could not even start from them")
	}
}
