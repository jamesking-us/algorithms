// The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.
//
// The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
// step size adapts by the one-fifth success rule: after a success it grows by a factor grow,
// after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
// long steps while the way ahead is easy, short ones near the minimum.
package evolutionstrategy

import (
	"algoviz"
	"algoviz/fmath"
)

const (
	ln10        = 2.302585092994046
	ringCorners = 24 // corners of the polygon drawn for the circle of radius sigma
)

// surface: with dx = x − cx, f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and
// bend 0, a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
type surface struct {
	cx, cy, stretch, bend float64
}

// value is the function to minimise. Lower is better.
func value(s surface, x, y float64) float64 {
	dx := x - s.cx
	r := y - s.cy - s.bend*dx*dx
	return dx*dx + s.stretch*r*r
}

func log10(v float64) float64 {
	return fmath.Log(max(v, 1e-30)) / ln10
}

// showReach draws the circle of radius sigma round the parent: most children land within it.
func showReach(plane *algoviz.Plane, ring [][2]float64, x, y, sigma float64) {
	var circle [][2]float64
	for _, p := range ring {
		circle = append(circle, [2]float64{x + sigma*p[0], y + sigma*p[1]})
	}
	plane.Path("step size", circle, true, "frontier")
}

// evolve runs the strategy for a number of generations. Returns the final parent.
func evolve(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, s surface, startX,
	startY, sigma, grow float64, generations int, prng *algoviz.Prng) (float64, float64) {
	shrink := fmath.Exp(-fmath.Log(grow) / 4.0) // grow^(-1/4): four failures undo one success
	var ring [][2]float64
	for k := 0; k < ringCorners; k++ {
		ring = append(ring, [2]float64{fmath.Cos(2.0 * fmath.Pi * float64(k) / ringCorners),
			fmath.Sin(2.0 * fmath.Pi * float64(k) / ringCorners)})
	}
	x := startX
	y := startY
	here := value(s, x, y)
	parent := plane.AddPoint(x, y, "parent", "dot")
	plane.Path("trail", [][2]float64{{x, y}}, false, "path")
	showReach(plane, ring, x, y, sigma)
	chart.Add("value", 0, log10(here))
	chart.Add("step size", 0, log10(sigma))
	successes := 0

	for generation := 1; generation <= generations; generation++ {
		cx := x + sigma*prng.NextGaussian()
		cy := y + sigma*prng.NextGaussian()
		child := plane.AddPoint(cx, cy, "child", "dot")
		plane.Probe(child)
		there := value(s, cx, cy)
		if there <= here { // the child is at least as good: it replaces the parent, and the steps grow
			x = cx
			y = cy
			here = there
			plane.Move(parent, x, y)
			plane.Extend("trail", x, y)
			successes++
			t.Set("successes", successes)
			sigma = sigma * grow
		} else { // the parent survives, and the steps shrink
			plane.Mark(child, "rejected")
			sigma = sigma * shrink
		}
		plane.Remove(child)
		t.Set("sigma", sigma)
		showReach(plane, ring, x, y, sigma)
		chart.Add("value", float64(generation), log10(here))
		chart.Add("step size", float64(generation), log10(sigma))
	}

	plane.Mark(parent, "done")
	rate := 0.0
	if generations > 0 {
		rate = float64(successes) / float64(generations)
	}
	t.Set("success rate", rate)
	return x, y
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	given := input.Get("surface")
	s := surface{given.At(0).Float(), given.At(1).Float(), given.At(2).Float(), given.At(3).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return fmath.Log(1.0 + value(s, x, y)) }, false)
	t.Legend("path", "Parent's trail")
	t.Legend("frontier", "Circle of radius sigma")
	t.Legend("rejected", "Worse child")
	t.Legend("done", "Final parent")
	t.Note("The colours show log(1 + f), lower is better")
	chart := t.Plot("progress", []string{"value", "step size"}, "generation", "log₁₀")
	start := input.Get("start")
	evolve(plane, chart, t, s, start.At(0).Float(), start.At(1).Float(), input.Get("sigma").Float(),
		input.Get("grow").Float(), input.Get("generations").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
