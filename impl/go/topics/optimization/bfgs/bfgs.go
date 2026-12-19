// BFGS: a quasi-Newton method that learns the curvature of the function from its own steps.
//
// Keep a matrix H that stands in for the inverse of the Hessian, starting from the identity.
// Each iteration steps along p = −H·g with a backtracking line search, and then corrects H so
// that it maps the change in gradient y back to the step s just taken (H·y = s). No second
// derivative is ever computed, yet near the minimum the steps become Newton steps.
package bfgs

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	ln10        = 2.302585092994046
	armijo      = 1e-4 // the share of the predicted drop a step must achieve
	maxHalvings = 40
)

type vec = [2]float64

// surface: f = (x − 1)² + valley·(y − bend·x²)². With bend 1 and valley 100 it is Rosenbrock's banana;
// with bend 0 a stretched bowl.
type surface struct {
	valley, bend float64
}

// value is the function to minimise. Its minimum is 0, at (1, bend).
func value(s surface, x, y float64) float64 {
	r := y - s.bend*x*x
	return (x-1.0)*(x-1.0) + s.valley*r*r
}

func gradient(s surface, x, y float64) vec {
	r := y - s.bend*x*x
	return vec{2.0*(x-1.0) - 4.0*s.valley*s.bend*x*r, 2.0 * s.valley * r}
}

// lineSearch halves the step length from 1 until f drops by at least a small share of what the slope promises.
func lineSearch(s surface, x, g, p vec) float64 {
	here := value(s, x[0], x[1])
	slope := g[0]*p[0] + g[1]*p[1] // negative along a downhill direction
	alpha := 1.0
	for k := 0; k < maxHalvings; k++ {
		if value(s, x[0]+alpha*p[0], x[1]+alpha*p[1]) <= here+armijo*alpha*slope {
			break
		}
		alpha = alpha / 2.0
	}
	return alpha
}

// slopeDigits is log₁₀ of the length of the gradient, from its square.
func slopeDigits(g vec) float64 {
	gg := max(g[0]*g[0]+g[1]*g[1], 1e-32)
	return fmath.Log(gg) / (2.0 * ln10)
}

// update is the BFGS update of the inverse Hessian, in place: H ← (I − ρ·s·yᵀ)·H·(I − ρ·y·sᵀ) + ρ·s·sᵀ,
// ρ = 1 / (yᵀs).
//
// Written out for a symmetric H with v = H·y, this is
// H ← H + (yᵀs + yᵀv)·s·sᵀ / (yᵀs)² − (v·sᵀ + s·vᵀ) / (yᵀs).
// It is skipped, returning false, when yᵀs is not positive: the update would spoil H.
func update(h *[2][2]float64, s, y vec) bool {
	sy := s[0]*y[0] + s[1]*y[1]
	if sy <= 0.0 {
		return false
	}
	v := vec{h[0][0]*y[0] + h[0][1]*y[1], h[1][0]*y[0] + h[1][1]*y[1]}
	yv := y[0]*v[0] + y[1]*v[1]
	grow := (sy + yv) / (sy * sy)
	for i := 0; i < 2; i++ {
		for j := 0; j < 2; j++ {
			h[i][j] = h[i][j] + grow*s[i]*s[j] - (v[i]*s[j]+s[i]*v[j])/sy
		}
	}
	return true
}

func showH(table *algoviz.Grid, h [2][2]float64) {
	for i := 0; i < 2; i++ {
		for j := 0; j < 2; j++ {
			table.SetReal(i, j, h[i][j])
		}
	}
}

// race runs BFGS and steepest descent (with the same line search) from one start, a step each in turn.
func race(plane *algoviz.Plane, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, s surface,
	start vec, tolerance float64, maxSteps int) vec {
	limit := tolerance * tolerance
	x := vec{start[0], start[1]}
	g := gradient(s, x[0], x[1])
	h := [2][2]float64{{1.0, 0.0}, {0.0, 1.0}}
	bfgs := plane.AddPoint(x[0], x[1], "BFGS", "dot")
	plane.Path("BFGS trail", [][2]float64{{x[0], x[1]}}, false, "path")
	chart.Add("BFGS", 0, slopeDigits(g))
	showH(table, h)

	sd := vec{start[0], start[1]}
	sdG := vec{g[0], g[1]}
	descent := plane.AddPoint(sd[0], sd[1], "steepest descent", "dot")
	plane.Path("descent trail", [][2]float64{{sd[0], sd[1]}}, false, "visited")
	chart.Add("steepest descent", 0, slopeDigits(sdG))

	bfgsRunning := g[0]*g[0]+g[1]*g[1] >= limit
	descentRunning := bfgsRunning
	for step := 1; step <= maxSteps; step++ {
		if !bfgsRunning && !descentRunning {
			break
		}
		if bfgsRunning {
			p := vec{-(h[0][0]*g[0] + h[0][1]*g[1]), -(h[1][0]*g[0] + h[1][1]*g[1])}
			alpha := lineSearch(s, x, g, p)
			stepS := vec{alpha * p[0], alpha * p[1]}
			x = vec{x[0] + stepS[0], x[1] + stepS[1]}
			newG := gradient(s, x[0], x[1])
			changeY := vec{newG[0] - g[0], newG[1] - g[1]}
			g = newG
			plane.Move(bfgs, x[0], x[1])
			plane.Extend("BFGS trail", x[0], x[1])
			table.SetReal(2, 0, stepS[0])
			table.SetReal(2, 1, stepS[1])
			table.SetReal(3, 0, changeY[0])
			table.SetReal(3, 1, changeY[1])
			if update(&h, stepS, changeY) {
				showH(table, h)
			} else {
				t.Note("yᵀs is not positive: keep H as it is")
			}
			chart.Add("BFGS", float64(step), slopeDigits(g))
			if g[0]*g[0]+g[1]*g[1] < limit {
				bfgsRunning = false
				plane.Mark(bfgs, "done")
				t.Set("BFGS stopped after", step)
			}
		}
		if descentRunning {
			p := vec{-sdG[0], -sdG[1]}
			alpha := lineSearch(s, sd, sdG, p)
			sd = vec{sd[0] + alpha*p[0], sd[1] + alpha*p[1]}
			sdG = gradient(s, sd[0], sd[1])
			plane.Move(descent, sd[0], sd[1])
			plane.Extend("descent trail", sd[0], sd[1])
			chart.Add("steepest descent", float64(step), slopeDigits(sdG))
			if sdG[0]*sdG[0]+sdG[1]*sdG[1] < limit {
				descentRunning = false
				plane.Mark(descent, "done")
				t.Set("steepest descent stopped after", step)
			}
		}
	}

	if bfgsRunning || descentRunning {
		t.Note("Reached the steps limit, " + strconv.Itoa(maxSteps))
	}
	return x
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	given := input.Get("surface")
	s := surface{given.At(0).Float(), given.At(1).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return fmath.Log(1.0 + value(s, x, y)) }, false)
	answer := plane.AddPoint(1.0, s.bend, "minimum", "diamond")
	plane.Mark(answer, "target")
	t.Legend("path", "BFGS")
	t.Legend("visited", "Steepest descent")
	t.Note("The colours show log(1 + f); the diamond is the minimum")
	table := t.Table("BFGS", []string{"H row 1", "H row 2", "step s", "gradient change y"}, []string{"x", "y"})
	chart := t.Plot("slope", []string{"steepest descent", "BFGS"}, "step", "log₁₀ of the slope")
	start := input.Get("start")
	race(plane, table, chart, t, s, vec{start.At(0).Float(), start.At(1).Float()},
		input.Get("tolerance").Float(), input.Get("max_steps").Int())
}
