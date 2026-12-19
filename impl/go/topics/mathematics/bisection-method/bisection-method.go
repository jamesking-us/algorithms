// Bisection method: trap a root between two points where the function has opposite signs, then halve the gap.
package bisectionmethod

import (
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

// sameSign tells whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow.
func sameSign(p, q float64) bool { return (p < 0.0) == (q < 0.0) }

// bisect returns an x within tolerance of a root in [a, b], or false if f(a) and f(b) have the same sign.
func bisect(coefficients []float64, a, b, tolerance float64, maxSteps int, plane *algoviz.Plane, chart *algoviz.Plot,
	t *algoviz.Tracer) (float64, bool) {
	fa := value(coefficients, a)
	fb := value(coefficients, b)
	left := plane.AddPoint(a, fa, "a", "dot")
	right := plane.AddPoint(b, fb, "b", "dot")
	plane.Path("bracket", [][2]float64{{a, 0.0}, {b, 0.0}}, false, "frontier")
	if fa == 0.0 {
		plane.Mark(left, "path")
		return a, true
	}
	if fb == 0.0 {
		plane.Mark(right, "path")
		return b, true
	}
	if sameSign(fa, fb) {
		plane.MarkAll([]int{left, right}, "rejected")
		t.Note("f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start")
		return 0, false
	}

	middle := -1
	for step := 1; step <= maxSteps; step++ {
		m := a + (b-a)/2
		fm := value(coefficients, m)
		if middle < 0 {
			middle = plane.AddPoint(m, fm, "m", "diamond")
		} else {
			plane.Move(middle, m, fm)
		}
		plane.Probe(middle)
		errorBound := (b - a) / 2 // the root lies in [a, b], so it is at most this far from m
		chart.Add("error bound", float64(step), fmath.Log(errorBound)/fmath.Log(10.0))
		t.Set("m", m)
		t.Set("f(m)", fm)
		t.Set("error bound", errorBound)
		if fm == 0.0 || errorBound <= tolerance {
			plane.Mark(middle, "path")
			return m, true
		}
		// The sign test: the root is in whichever half still has a change of sign.
		if sameSign(fa, fm) {
			plane.Path("dropped half", [][2]float64{{a, 0.0}, {m, 0.0}}, false, "rejected")
			a = m
			fa = fm
			plane.Move(left, a, fa)
		} else {
			plane.Path("dropped half", [][2]float64{{m, 0.0}, {b, 0.0}}, false, "rejected")
			b = m
			fb = fm
			plane.Move(right, b, fb)
		}
		plane.Path("bracket", [][2]float64{{a, 0.0}, {b, 0.0}}, false, "frontier")
	}
	t.Note("Out of steps after " + strconv.Itoa(maxSteps) + " halvings: the root is somewhere in the bracket")
	return a + (b-a)/2, true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	coefficients := input.Get("coefficients").Floats()
	t.Legend("frontier", "Bracket")
	plane := t.Plane("curve", input.Get("plane"))
	samples := 48
	var curve [][2]float64
	for k := 0; k <= samples; k++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(k)/float64(samples)
		curve = append(curve, [2]float64{x, value(coefficients, x)})
	}
	plane.Path("curve", curve, false, nil)
	plane.Path("axis", [][2]float64{{plane.XMin(), 0.0}, {plane.XMax(), 0.0}}, false, nil)
	chart := t.Plot("error", []string{"error bound"}, "step", "log10 error bound")
	bisect(coefficients, input.Get("a").Float(), input.Get("b").Float(), input.Get("tolerance").Float(),
		input.Get("max_steps").Int(), plane, chart, t)
}
