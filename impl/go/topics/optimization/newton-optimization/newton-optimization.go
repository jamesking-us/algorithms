// Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.
//
// At each point take the gradient g and the Hessian H (the second derivatives) and solve
// H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
// positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
// version then adds a multiple of the identity to H, and halves the step until f goes down.
package newtonoptimization

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	ln10        = 2.302585092994046
	maxHalvings = 30
)

// surface: f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²: a double well in x, a pull towards
// x = 1, and a valley along the curve y = bend·x².
type surface struct {
	well, pull, valley, bend float64
}

// value is the function to minimise. Lower is better.
func value(s surface, x, y float64) float64 {
	w := x*x - 1.0
	r := y - s.bend*x*x
	return s.well*w*w + s.pull*(x-1.0)*(x-1.0) + s.valley*r*r
}

// gradient is the first derivatives: which way and how steeply f rises.
func gradient(s surface, x, y float64) (float64, float64) {
	r := y - s.bend*x*x
	gx := 4.0*s.well*x*(x*x-1.0) + 2.0*s.pull*(x-1.0) - 4.0*s.valley*s.bend*x*r
	gy := 2.0 * s.valley * r
	return gx, gy
}

// hessian is the second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric.
func hessian(s surface, x, y float64) (float64, float64, float64) {
	r := y - s.bend*x*x
	hxx := s.well*(12.0*x*x-4.0) + 2.0*s.pull - 4.0*s.valley*s.bend*r + 8.0*s.valley*s.bend*s.bend*x*x
	hxy := -4.0 * s.valley * s.bend * x
	hyy := 2.0 * s.valley
	return hxx, hxy, hyy
}

// shape says what the quadratic model looks like, from the signs of det H and hxx.
func shape(hxx, hxy, hyy float64) string {
	det := hxx*hyy - hxy*hxy
	if det > 0 {
		if hxx > 0 {
			return "positive definite: a bowl"
		}
		return "negative definite: a cap"
	}
	if det < 0 {
		return "indefinite: a saddle"
	}
	return "singular: a trough"
}

// slopeDigits is log₁₀ of the length of the gradient, from its square, so that no square root is needed.
func slopeDigits(gx, gy float64) float64 {
	gg := max(gx*gx+gy*gy, 1e-32)
	return fmath.Log(gg) / (2.0 * ln10)
}

func clamp(v, low, high float64) float64 {
	return min(max(v, low), high)
}

func show(table *algoviz.Grid, row int, a, b float64) {
	table.SetReal(row, 0, a)
	table.SetReal(row, 1, b)
}

// race runs Newton's method and gradient descent from the same start, a step each in turn. Returns
// Newton's point.
func race(plane *algoviz.Plane, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, s surface,
	startX, startY float64, damped bool, rate, tolerance float64, maxSteps int) (float64, float64) {
	limit := tolerance * tolerance // compare squared lengths, so no square root is needed
	x := startX
	y := startY
	newton := plane.AddPoint(x, y, "Newton", "dot")
	plane.Path("Newton trail", [][2]float64{{x, y}}, false, "path")
	gdX := startX
	gdY := startY
	descent := plane.AddPoint(gdX, gdY, "gradient descent", "dot")
	plane.Path("descent trail", [][2]float64{{gdX, gdY}}, false, "visited")
	g0, g1 := gradient(s, x, y)
	chart.Add("Newton", 0, slopeDigits(g0, g1))
	chart.Add("gradient descent", 0, slopeDigits(g0, g1))
	newtonRunning := g0*g0+g1*g1 >= limit
	descentRunning := newtonRunning

	for step := 1; step <= maxSteps; step++ {
		if !newtonRunning && !descentRunning {
			break
		}
		t.Set("step", step)
		if newtonRunning {
			plane.Probe(newton)
			gx, gy := gradient(s, x, y)
			hxx, hxy, hyy := hessian(s, x, y)
			show(table, 0, gx, gy)
			show(table, 1, hxx, hxy)
			show(table, 2, hxy, hyy)
			t.Set("Hessian", shape(hxx, hxy, hyy))
			// Damping: shift H by a multiple of the identity until it is a bowl.
			shift := 0.0
			if damped {
				for !(hxx+shift > 0 && (hxx+shift)*(hyy+shift)-hxy*hxy > 0) {
					if shift == 0.0 {
						shift = 1.0
					} else {
						shift = 2.0 * shift
					}
				}
				t.Set("shift", shift)
			}
			a := hxx + shift
			d := hyy + shift
			det := a*d - hxy*hxy
			if det == 0.0 {
				t.Note("The Hessian is singular: H·d = −g has no single solution")
				newtonRunning = false
			} else {
				// Solve H·d = −g by Cramer's rule.
				dx := -(d*gx - hxy*gy) / det
				dy := -(a*gy - hxy*gx) / det
				show(table, 3, dx, dy)
				alpha := 1.0
				if damped { // halve the step until f goes down
					here := value(s, x, y)
					halvings := 0
					for value(s, x+alpha*dx, y+alpha*dy) > here && halvings < maxHalvings {
						alpha = alpha / 2.0
						halvings++
					}
					t.Set("step length", alpha)
				}
				nx := clamp(x+alpha*dx, plane.XMin(), plane.XMax())
				ny := clamp(y+alpha*dy, plane.YMin(), plane.YMax())
				plane.Path("Newton step", [][2]float64{{x, y}, {nx, ny}}, false, "frontier")
				x = nx
				y = ny
				plane.Move(newton, x, y)
				plane.Extend("Newton trail", x, y)
				g0, g1 = gradient(s, x, y)
				chart.Add("Newton", float64(step), slopeDigits(g0, g1))
				if g0*g0+g1*g1 < limit {
					newtonRunning = false
					plane.Path("Newton step", nil, false, nil)
					c0, c1, c2 := hessian(s, x, y)
					t.Set("Hessian", shape(c0, c1, c2))
					state := "rejected"
					if c0*c2-c1*c1 > 0 && c0 > 0 {
						state = "done"
					}
					plane.Mark(newton, state)
					t.Set("Newton stopped after", step)
				}
			}
		}
		if descentRunning {
			g0, g1 = gradient(s, gdX, gdY)
			gdX = clamp(gdX-rate*g0, plane.XMin(), plane.XMax())
			gdY = clamp(gdY-rate*g1, plane.YMin(), plane.YMax())
			plane.Move(descent, gdX, gdY)
			plane.Extend("descent trail", gdX, gdY)
			g0, g1 = gradient(s, gdX, gdY)
			chart.Add("gradient descent", float64(step), slopeDigits(g0, g1))
			if g0*g0+g1*g1 < limit {
				descentRunning = false
				plane.Mark(descent, "done")
				t.Set("gradient descent stopped after", step)
			}
		}
	}

	if newtonRunning || descentRunning {
		t.Note("Reached the steps limit, " + strconv.Itoa(maxSteps))
	}
	return x, y
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	given := input.Get("surface")
	s := surface{given.At(0).Float(), given.At(1).Float(), given.At(2).Float(), given.At(3).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return fmath.Log(1.0 + value(s, x, y)) }, false)
	t.Legend("path", "Newton's method")
	t.Legend("visited", "Gradient descent")
	t.Legend("frontier", "Newton step")
	t.Legend("done", "Minimum")
	t.Legend("rejected", "Not a minimum")
	t.Note("The colours show log(1 + f), so that the floor of a deep valley stands out")
	table := t.Table("Newton", []string{"gradient g", "Hessian row 1", "Hessian row 2", "step d"}, []string{"x", "y"})
	chart := t.Plot("slope", []string{"gradient descent", "Newton"}, "step", "log₁₀ of the slope")
	start := input.Get("start")
	race(plane, table, chart, t, s, start.At(0).Float(), start.At(1).Float(),
		input.Get("damped").Bool(), input.Get("rate").Float(), input.Get("tolerance").Float(), input.Get("max_steps").Int())
}
