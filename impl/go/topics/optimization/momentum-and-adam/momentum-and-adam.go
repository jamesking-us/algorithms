// Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind.
package momentumandadam

import (
	"math"

	"algoviz"
)

// surface is a surface. With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴.
// Positive a and b make a bowl. A negative b with a positive q makes a saddle:
// a ridge along dy = 0 with a trough on either side of it.
type surface struct {
	cx, cy, a, b, q float64
}

// trailColours: the trail of each method is drawn in the colour its line has on the chart.
var trailColours = []string{"tree", "active", "done"}

// value is the function to minimise. Lower is better.
func value(s surface, x, y float64) float64 {
	dx := x - s.cx
	dy := y - s.cy
	return s.a*dx*dx + s.b*dy*dy + s.q*dy*dy*dy*dy
}

// gradient is the slope at a position, along x and along y: how fast the value rises. It points uphill.
func gradient(s surface, x, y float64) (float64, float64) {
	dx := x - s.cx
	dy := y - s.cy
	return 2.0 * s.a * dx, 2.0*s.b*dy + 4.0*s.q*dy*dy*dy
}

// method is a way of turning the gradient where it stands into the step to take, along x and along y.
type method interface {
	step(gx, gy float64) (float64, float64)
}

// plain is plain gradient descent: every step is the rate times the gradient, downhill.
type plain struct {
	rate float64
}

func (m *plain) step(gx, gy float64) (float64, float64) {
	return -m.rate * gx, -m.rate * gy
}

// momentum is gradient descent with a velocity: each step keeps a fraction of the step before it.
type momentum struct {
	rate, keep float64
	vx, vy     float64
}

func (m *momentum) step(gx, gy float64) (float64, float64) {
	// Slopes that keep their sign add up; slopes that keep changing sign cancel.
	m.vx = m.keep*m.vx - m.rate*gx
	m.vy = m.keep*m.vy - m.rate*gy
	return m.vx, m.vy
}

// adam keeps, for each coordinate, a running mean of the slope divided by its typical size.
type adam struct {
	rate, beta1, beta2, epsilon float64
	mean                        [2]float64 // running mean of each slope
	square                      [2]float64 // running mean of each slope squared
	weight1                     float64    // beta1 to the power of the number of steps taken
	weight2                     float64    // beta2 to the same power
}

func newAdam(rate, beta1, beta2, epsilon float64) *adam {
	return &adam{rate: rate, beta1: beta1, beta2: beta2, epsilon: epsilon, weight1: 1.0, weight2: 1.0}
}

func (m *adam) step(gx, gy float64) (float64, float64) {
	m.weight1 *= m.beta1
	m.weight2 *= m.beta2
	slopes := [2]float64{gx, gy}
	move := [2]float64{0.0, 0.0}
	for k := 0; k < 2; k++ {
		slope := slopes[k]
		m.mean[k] = m.beta1*m.mean[k] + (1.0-m.beta1)*slope
		m.square[k] = m.beta2*m.square[k] + (1.0-m.beta2)*slope*slope
		// Both means start at zero, which drags them low at first. Dividing by one
		// minus the weight undoes exactly that.
		fairMean := m.mean[k] / (1.0 - m.weight1)
		fairSquare := m.square[k] / (1.0 - m.weight2)
		move[k] = -m.rate * fairMean / (math.Sqrt(fairSquare) + m.epsilon)
	}
	return move[0], move[1]
}

// race runs every method from the same start, one step each in turn. Returns where each one ends.
//
// A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
func race(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, s surface, start [2]float64,
	names []string, methods []method, tolerance float64, maxSteps int) [][2]float64 {
	count := len(methods)
	xs := make([]float64, count)
	ys := make([]float64, count)
	settled := make([]bool, count)
	var points []int
	for k := 0; k < count; k++ {
		xs[k] = start[0]
		ys[k] = start[1]
		point := plane.AddPoint(xs[k], ys[k], names[k], "dot")
		plane.Group(point, k)
		plane.Path(names[k]+" trail", [][2]float64{{xs[k], ys[k]}}, false, trailColours[k%3])
		chart.Add(names[k], 0, value(s, xs[k], ys[k]))
		points = append(points, point)
	}

	running := count
	for step := 1; step <= maxSteps; step++ {
		if running == 0 {
			break
		}
		t.Set("step", step)
		for k := 0; k < count; k++ {
			if settled[k] {
				continue
			}
			gx, gy := gradient(s, xs[k], ys[k])
			if math.Sqrt(gx*gx+gy*gy) < tolerance {
				settled[k] = true
				running--
				t.Set(names[k]+" settled after", step-1)
				continue
			}

			dx, dy := methods[k].step(gx, gy)
			// A step that would leave the map stops at its edge.
			xs[k] = min(max(xs[k]+dx, plane.XMin()), plane.XMax())
			ys[k] = min(max(ys[k]+dy, plane.YMin()), plane.YMax())
			plane.Move(points[k], xs[k], ys[k])
			plane.Extend(names[k]+" trail", xs[k], ys[k])
			chart.Add(names[k], float64(step), value(s, xs[k], ys[k]))
		}
	}

	var ends [][2]float64
	for k := 0; k < count; k++ {
		ends = append(ends, [2]float64{xs[k], ys[k]})
	}
	return ends
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shape := input.Get("surface")
	s := surface{shape.At(0).Float(), shape.At(1).Float(), shape.At(2).Float(), shape.At(3).Float(), shape.At(4).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(33, 33, func(x, y float64) float64 { return value(s, x, y) }, false)
	t.Note("Lower is better: all three methods start together and look for the lowest ground")
	names := []string{"plain", "momentum", "Adam"}
	chart := t.Plot("value", names, "step", "value")
	methods := []method{
		&plain{rate: input.Get("rate").Float()},
		&momentum{rate: input.Get("rate").Float(), keep: input.Get("momentum").Float()},
		newAdam(input.Get("adam_rate").Float(), input.Get("beta1").Float(),
			input.Get("beta2").Float(), input.Get("epsilon").Float()),
	}
	start := [2]float64{input.Get("start").At(0).Float(), input.Get("start").At(1).Float()}
	race(plane, chart, t, s, start, names, methods, input.Get("tolerance").Float(), input.Get("max_steps").Int())
}
