// Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.
//
// Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
// method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
// along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.
package rungekutta

import (
	"math"

	"algoviz"
	"algoviz/fmath"
)

// equation is y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth).
type equation struct {
	kind   string
	rate   float64
	t0, y0 float64
}

func (f equation) slope(t, y float64) float64 {
	if f.kind == "logistic" {
		return f.rate * y * (1.0 - y)
	}
	return f.rate * y
}

// exact is the true solution through (t0, y0), worked out on paper, for measuring the error.
func (f equation) exact(t float64) float64 {
	growth := fmath.Exp(f.rate * (t - f.t0))
	if f.kind == "logistic" {
		return f.y0 * growth / (1.0 - f.y0 + f.y0*growth)
	}
	return f.y0 * growth
}

// eulerStep takes one step along the slope at the start.
func eulerStep(f equation, t, y, h float64) float64 {
	return y + h*f.slope(t, y)
}

// rk4Step takes one step along a weighted average of four slopes, each drawn as a short line where it was measured.
func rk4Step(f equation, t, y, h float64, plane *algoviz.Plane) float64 {
	half := h / 2.0
	k1 := f.slope(t, y)
	plane.Path("slope k1", slopeMark(t, y, k1, h), false, "active")
	k2 := f.slope(t+half, y+half*k1)
	plane.Path("slope k2", slopeMark(t+half, y+half*k1, k2, h), false, "active")
	k3 := f.slope(t+half, y+half*k2)
	plane.Path("slope k3", slopeMark(t+half, y+half*k2, k3, h), false, "active")
	k4 := f.slope(t+h, y+h*k3)
	plane.Path("slope k4", slopeMark(t+h, y+h*k3, k4, h), false, "active")
	return y + h*(k1+2.0*k2+2.0*k3+k4)/6.0
}

// slopeMark is a short line through (t, y) with the given slope, a quarter of a step to either side.
func slopeMark(t, y, slope, h float64) [][2]float64 {
	reach := h / 4.0
	return [][2]float64{{t - reach, y - reach*slope}, {t + reach, y + reach*slope}}
}

// logError is log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.
func logError(estimate, exact float64) float64 {
	return fmath.Log(math.Max(math.Abs(estimate-exact), 1e-16)) / fmath.Log(10.0)
}

// solve takes steps steps of size h with both methods side by side. It returns where each ends.
func solve(f equation, h float64, steps int, plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer) (float64, float64) {
	byEuler := f.y0
	byRk4 := f.y0
	plane.Path("Euler path", [][2]float64{{f.t0, byEuler}}, false, "rejected")
	plane.Path("RK4 path", [][2]float64{{f.t0, byRk4}}, false, "path")
	for step := 1; step <= steps; step++ {
		start := f.t0 + float64(step-1)*h // from t0 each time, so that rounding does not pile up
		byEuler = eulerStep(f, start, byEuler, h)
		plane.Extend("Euler path", start+h, byEuler)
		byRk4 = rk4Step(f, start, byRk4, h, plane)
		plane.Extend("RK4 path", start+h, byRk4)
		exact := f.exact(f.t0 + float64(step)*h)
		t.Set("t", f.t0+float64(step)*h)
		t.Set("Euler", byEuler)
		t.Set("RK4", byRk4)
		t.Set("exact", exact)
		chart.Add("Euler", f.t0+float64(step)*h, logError(byEuler, exact))
		chart.Add("RK4", f.t0+float64(step)*h, logError(byRk4, exact))
	}
	for _, name := range []string{"slope k1", "slope k2", "slope k3", "slope k4"} {
		plane.Path(name, nil, false, nil)
	}
	return byEuler, byRk4
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Euler")
	t.Legend("path", "RK4")
	t.Legend("active", "RK4's four slopes")
	f := equation{input.Get("equation").Str(), input.Get("rate").Float(), input.Get("t0").Float(), input.Get("y0").Float()}
	h := input.Get("step").Float()
	steps := input.Get("steps").Int()
	plane := t.Plane("solution", input.Get("plane"))
	samples := 64
	var curve [][2]float64
	for k := 0; k <= samples; k++ {
		time := f.t0 + float64(steps)*h*float64(k)/float64(samples)
		curve = append(curve, [2]float64{time, f.exact(time)})
	}
	plane.Path("exact solution", curve, false, nil)
	chart := t.Plot("errors", []string{"Euler", "RK4"}, "t", "log10 error")
	solve(f, h, steps, plane, chart, t)
}
