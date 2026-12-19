// The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.
//
// With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
// y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
// feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
// (x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
// V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
// Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
// spirals outwards.
package predatorprey

import (
	"algoviz"
	"algoviz/fmath"
)

// model holds the four rates of the Lotka-Volterra equations.
type model struct {
	alpha, beta, gamma, delta float64
}

// slope is {x', y'}: how fast prey and predators change.
func (m model) slope(x, y float64) (float64, float64) {
	return m.alpha*x - m.beta*x*y, m.delta*x*y - m.gamma*y
}

// conserved is V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit.
func (m model) conserved(x, y float64) float64 {
	return m.delta*x - m.gamma*fmath.Log(x) + m.beta*y - m.alpha*fmath.Log(y)
}

// rk4Step takes one step along a weighted average of the slopes at the start, twice at the middle and at the end.
func rk4Step(f model, x, y, h float64) (float64, float64) {
	k1x, k1y := f.slope(x, y)
	k2x, k2y := f.slope(x+h/2.0*k1x, y+h/2.0*k1y)
	k3x, k3y := f.slope(x+h/2.0*k2x, y+h/2.0*k2y)
	k4x, k4y := f.slope(x+h*k3x, y+h*k3y)
	return x + h/6.0*(k1x+2.0*k2x+2.0*k3x+k4x), y + h/6.0*(k1y+2.0*k2y+2.0*k3y+k4y)
}

// showConserved shows V, which is only defined while both populations are positive.
func showConserved(t *algoviz.Tracer, name string, f model, x, y float64) {
	if x > 0.0 && y > 0.0 {
		t.Set(name, f.conserved(x, y))
	}
}

// eulerStep takes one step along the slope at the start.
func eulerStep(f model, x, y, h float64) (float64, float64) {
	kx, ky := f.slope(x, y)
	return x + h*kx, y + h*ky
}

// simulate takes steps steps of size h from (x, y), drawing the populations over time and the orbit in the phase
// plane. With euler, also follow Euler's method from the same start. Returns where RK4 ends.
func simulate(f model, x, y, h float64, steps int, euler bool, plane *algoviz.Plane,
	chart *algoviz.Plot, t *algoviz.Tracer) (float64, float64) {
	now := plane.AddPoint(x, y, "now", "dot")
	plane.Path("RK4 orbit", [][2]float64{{x, y}}, false, "path")
	chart.Add("prey", 0, x)
	chart.Add("predators", 0, y)
	showConserved(t, "V (RK4)", f, x, y)
	ex := x
	ey := y
	if euler {
		plane.Path("Euler orbit", [][2]float64{{ex, ey}}, false, "pivot")
	}
	for step := 1; step <= steps; step++ {
		x, y = rk4Step(f, x, y, h)
		plane.Extend("RK4 orbit", x, y)
		plane.Move(now, x, y)
		chart.Add("prey", float64(step)*h, x)
		chart.Add("predators", float64(step)*h, y)
		showConserved(t, "V (RK4)", f, x, y)
		if euler {
			ex, ey = eulerStep(f, ex, ey, h)
			plane.Extend("Euler orbit", ex, ey)
			showConserved(t, "V (Euler)", f, ex, ey)
		}
	}
	return x, y
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "RK4 orbit")
	t.Legend("pivot", "Euler orbit")
	f := model{input.Get("alpha").Float(), input.Get("beta").Float(), input.Get("gamma").Float(),
		input.Get("delta").Float()}
	plane := t.Plane("phase plane", input.Get("plane"))
	plane.AddPoint(f.gamma/f.delta, f.alpha/f.beta, "equilibrium", "diamond")
	chart := t.Plot("populations", []string{"prey", "predators"}, "time", "population")
	h := input.Get("step").Float()
	t.Set("h", h)
	simulate(f, input.Get("prey").Float(), input.Get("predators").Float(), h, input.Get("steps").Int(),
		input.Get("euler").Bool(), plane, chart, t)
}
