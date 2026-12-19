// Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.
//
// The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
// drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
// with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
// fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
// random-walk Metropolis-Hastings chain runs on the same density for comparison.
package hamiltonianmontecarlo

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// target is -log of an unnormalised density on the plane, and its gradient.
type target struct {
	banana bool
	rho    float64
	bend   float64
	width  float64
}

func newTarget(spec algoviz.JSON) *target {
	g := &target{}
	g.banana = spec.Get("kind").Str() == "banana"
	if g.banana {
		g.rho = 0.0
		g.bend = spec.Get("bend").Float()
		g.width = spec.Get("width").Float()
	} else {
		g.rho = spec.Get("rho").Float()
		g.bend = 0.0
		g.width = 1.0
	}
	return g
}

// energy is U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² - 1))² / (2w²).
func (g *target) energy(x, y float64) float64 {
	if g.banana {
		bent := y - g.bend*(x*x-1.0)
		return x*x/2.0 + bent*bent/(2.0*g.width*g.width)
	}
	return (x*x - 2.0*g.rho*x*y + y*y) / (2.0 * (1.0 - g.rho*g.rho))
}

func (g *target) gradient(x, y float64) []float64 {
	if g.banana {
		bent := (y - g.bend*(x*x-1.0)) / (g.width * g.width)
		return []float64{x - 2.0*g.bend*x*bent, bent}
	}
	scale := 1.0 - g.rho*g.rho
	return []float64{(x - g.rho*y) / scale, (y - g.rho*x) / scale}
}

func (g *target) density(x, y float64) float64 {
	return fmath.Exp(-g.energy(x, y))
}

// slide holds the positions a leapfrog run visited and the momentum it ended with.
type slide struct {
	path [][2]float64
	px   float64
	py   float64
}

// leapfrog takes a half step of momentum, then alternating full steps of position and momentum, then a last half
// step. Returns the positions visited and the final momentum.
func leapfrog(g *target, x, y, px, py, eps float64, steps int) slide {
	var path [][2]float64
	path = append(path, [2]float64{x, y})
	slope := g.gradient(x, y)
	px -= eps / 2.0 * slope[0]
	py -= eps / 2.0 * slope[1]
	for step := 0; step < steps; step++ {
		x += eps * px
		y += eps * py
		path = append(path, [2]float64{x, y})
		slope = g.gradient(x, y)
		if step < steps-1 {
			px -= eps * slope[0]
			py -= eps * slope[1]
		}
	}
	px -= eps / 2.0 * slope[0]
	py -= eps / 2.0 * slope[1]
	return slide{path, px, py}
}

// accepted accepts with probability min(1, exp(logRatio)). A uniform number is drawn every time, accepted or not.
func accepted(prng *algoviz.Prng, logRatio float64) bool {
	u := prng.NextDouble()
	return logRatio >= 0.0 || u < fmath.Exp(logRatio)
}

// squareRoot is Newton's method for the square root: the same steps in every language.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	guess := 1.0
	if x > 1.0 {
		guess = x
	}
	for n := 0; n < 80; n++ {
		better := 0.5 * (guess + x/guess)
		if better >= guess {
			break
		}
		guess = better
	}
	return guess
}

// meanJump is the average distance from one sample to the next; a rejection counts as a jump of zero.
func meanJump(xs, ys []float64) float64 {
	total := 0.0
	for k := 1; k < len(xs); k++ {
		dx := xs[k] - xs[k-1]
		dy := ys[k] - ys[k-1]
		total += squareRoot(dx*dx + dy*dy)
	}
	return total / float64(len(xs)-1)
}

// lagOne is the correlation between each sample's x and the next one's: near 1 means the chain barely moves.
func lagOne(values []float64) float64 {
	mean := 0.0
	for _, v := range values {
		mean += v
	}
	mean /= float64(len(values))
	top := 0.0
	bottom := 0.0
	for k := 0; k < len(values); k++ {
		bottom += (values[k] - mean) * (values[k] - mean)
		if k > 0 {
			top += (values[k] - mean) * (values[k-1] - mean)
		}
	}
	if bottom > 0.0 {
		return top / bottom
	}
	return 1.0
}

// onePlace writes a non-negative number as text with one decimal, the same in every language.
func onePlace(x float64) string {
	tenths := int(x*10.0 + 0.5)
	return strconv.Itoa(tenths/10) + "." + strconv.Itoa(tenths%10)
}

func last(values []float64) float64 {
	return values[len(values)-1]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	g := newTarget(input.Get("target"))
	eps := input.Get("eps").Float()
	steps := input.Get("steps").Int()
	walk := input.Get("walk").Float()
	samples := input.Get("samples").Int()
	t.Legend("path", "Accepted trajectory")
	t.Legend("rejected", "Rejected trajectory")

	plane := t.Plane("target density", input.Get("plane"))
	plane.SetField(31, 31, g.density, false)
	chart := t.Plot("x of each sample", []string{"HMC", "random walk"}, "sample", "x")
	startX := input.Get("start").At(0).Float()
	startY := input.Get("start").At(1).Float()
	hx := []float64{startX}
	hy := []float64{startY}
	wx := []float64{startX}
	wy := []float64{startY}
	first := plane.Add(startX, startY)
	plane.Group(first, 0)
	hmcAccepted := 0
	walkAccepted := 0
	worst := 0.0
	t.Set("step size", eps)
	t.Set("leapfrog steps", steps)
	for n := 1; n <= samples; n++ {
		// HMC: a random push, a simulated slide, then accept or reject the end of the slide.
		x := last(hx)
		y := last(hy)
		px := prng.NextGaussian()
		py := prng.NextGaussian()
		start := g.energy(x, y) + (px*px+py*py)/2.0
		s := leapfrog(g, x, y, px, py, eps, steps)
		px = s.px
		py = s.py
		end := s.path[len(s.path)-1]
		endX := end[0]
		endY := end[1]
		finish := g.energy(endX, endY) + (px*px+py*py)/2.0
		errorTerm := finish - start
		t.Set("energy error", errorTerm)
		absError := errorTerm
		if absError < 0.0 {
			absError = -absError
		}
		absWorst := worst
		if absWorst < 0.0 {
			absWorst = -absWorst
		}
		if absError > absWorst {
			worst = errorTerm
		}
		if accepted(prng, start-finish) {
			plane.Path("trajectory", s.path, false, "path")
			point := plane.Add(endX, endY)
			plane.Group(point, 0)
			hx = append(hx, endX)
			hy = append(hy, endY)
			hmcAccepted++
		} else {
			plane.Path("trajectory", s.path, false, "rejected")
			hx = append(hx, x)
			hy = append(hy, y)
		}
		chart.Add("HMC", float64(n), last(hx))

		// Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
		x = last(wx)
		y = last(wy)
		dx := prng.NextGaussian()
		dy := prng.NextGaussian()
		newX := x + walk*dx
		newY := y + walk*dy
		if accepted(prng, g.energy(x, y)-g.energy(newX, newY)) {
			point := plane.AddPoint(newX, newY, nil, "diamond")
			plane.Group(point, 1)
			wx = append(wx, newX)
			wy = append(wy, newY)
			walkAccepted++
		} else {
			wx = append(wx, x)
			wy = append(wy, y)
		}
		chart.Add("random walk", float64(n), last(wx))
	}

	table := t.Table("chains", []string{"HMC", "random walk"},
		[]string{"accepted %", "mean jump", "lag-1 correlation of x"})
	table.Set(0, 0, 100*hmcAccepted/samples)
	table.Set(1, 0, 100*walkAccepted/samples)
	hmcJump := meanJump(hx, hy)
	walkJump := meanJump(wx, wy)
	table.SetReal(0, 1, hmcJump)
	table.SetReal(1, 1, walkJump)
	table.SetReal(0, 2, lagOne(hx))
	table.SetReal(1, 2, lagOne(wx))
	t.Set("largest energy error", worst)
	switch {
	case hmcAccepted*2 < samples:
		t.Note("Only " + strconv.Itoa(hmcAccepted) + " of " + strconv.Itoa(samples) + " trajectories accepted: with" +
			" steps this large the leapfrog does not keep the energy, the error grows, and exp(H_start - H_end) is tiny")
	case walkJump == 0.0:
		t.Note("Every random-walk proposal was rejected: that chain never left its starting point")
	case hmcJump > 2.0*walkJump:
		t.Note("Each HMC sample costs " + strconv.Itoa(steps) + " gradient evaluations but moves on average " +
			onePlace(hmcJump/walkJump) + " times as far as a random-walk step")
	default:
		t.Note("With L = " + strconv.Itoa(steps) + " the slide is too short to go anywhere: HMC moves barely further" +
			" than the random walk, and its samples stay strongly correlated")
	}
}
