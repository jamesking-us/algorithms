// Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition),
// then take it.
package backtrackinglinesearch

import (
	"strconv"

	"algoviz"
)

// surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²: a tilted
// bowl whose floor the last term bends.
type surface struct {
	cx, cy, a, b, c, bend float64
}

const (
	samples     = 32 // points on the drawn slice
	maxHalvings = 30
)

// value is the function to minimise. Lower is better.
func value(s surface, x, y float64) float64 {
	dx := x - s.cx
	dy := y - s.cy
	ridge := y - x*x
	return s.a*dx*dx + s.b*dy*dy + s.c*dx*dy + s.bend*ridge*ridge
}

// gradient is the slope along x and along y.
func gradient(s surface, x, y float64) (float64, float64) {
	dx := x - s.cx
	dy := y - s.cy
	ridge := y - x*x
	return 2.0*s.a*dx + s.c*dy - 4.0*s.bend*x*ridge, 2.0*s.b*dy + s.c*dx + 2.0*s.bend*ridge
}

func clamp(v, low, high float64) float64 {
	return min(max(v, low), high)
}

// descend is gradient descent whose every step length is found by backtracking. Returns where it stops.
//
// The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
// wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
// (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
func descend(landscape, slice *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, s surface,
	start [2]float64, firstStep, sufficient, tolerance float64, maxSteps int) (float64, float64) {
	x := start[0]
	y := start[1]
	walker := landscape.AddPoint(x, y, "x", "dot")
	landscape.Path("trail", [][2]float64{{x, y}}, false, "path")
	here := value(s, x, y)
	chart.Add("value", 0, here)
	limit := tolerance * tolerance // compare squared slopes, so no square root is needed
	var trials []int
	evaluations := 0

	for step := 1; step <= maxSteps; step++ {
		landscape.Probe(walker)
		gx, gy := gradient(s, x, y)
		slope2 := gx*gx + gy*gy // the slope along the downhill direction is −slope2
		if slope2 < limit {
			t.Note("The slope is below the tolerance: stop")
			return x, y
		}
		t.Set("step", step)
		slice.RemoveAll(trials)
		trials = nil
		scale := firstStep * slope2 // the drop the tangent predicts for the first trial step
		var curve [][2]float64
		for k := 0; k <= samples; k++ {
			share := float64(k) / samples
			along := value(s, x-firstStep*share*gx, y-firstStep*share*gy)
			curve = append(curve, [2]float64{share, clamp((along-here)/scale, slice.YMin(), slice.YMax())})
		}
		slice.Path("f along the step", curve, false, nil)

		alpha := firstStep
		halvings := 0
		trial := landscape.AddPoint(x, y, "trial", "diamond")
		var tx, ty, there float64
		for {
			tx = x - alpha*gx
			ty = y - alpha*gy
			landscape.Move(trial, clamp(tx, landscape.XMin(), landscape.XMax()),
				clamp(ty, landscape.YMin(), landscape.YMax()))
			there = value(s, tx, ty)
			evaluations++
			point := slice.AddPoint(alpha/firstStep, clamp((there-here)/scale, slice.YMin(), slice.YMax()), nil,
				"diamond")
			slice.Probe(point)
			trials = append(trials, point)
			// Armijo: the step must achieve at least a fixed share of the drop the slope promises.
			if there <= here-sufficient*alpha*slope2 {
				slice.Mark(point, "done")
				break
			}
			slice.Mark(point, "rejected")
			if halvings == maxHalvings {
				t.Note("The step has shrunk to nothing without enough decrease: stop")
				landscape.Remove(trial)
				return x, y
			}
			alpha = alpha / 2.0
			halvings++
		}
		t.Set("halvings", halvings)
		t.Set("step size", alpha)
		t.Set("evaluations", evaluations)
		landscape.Remove(trial)
		x = tx
		y = ty
		here = there
		landscape.Move(walker, x, y)
		landscape.Extend("trail", x, y)
		chart.Add("value", float64(step), here)
	}

	t.Note("Reached the steps limit, " + strconv.Itoa(maxSteps))
	return x, y
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shape := input.Get("surface")
	s := surface{shape.At(0).Float(), shape.At(1).Float(), shape.At(2).Float(),
		shape.At(3).Float(), shape.At(4).Float(), shape.At(5).Float()}
	landscape := t.Plane("landscape", input.Get("plane"))
	landscape.SetField(41, 41, func(x, y float64) float64 { return value(s, x, y) }, false)
	slice := t.Plane("slice", input.Get("slice"))
	sufficient := input.Get("sufficient").Float()
	slice.Path("tangent", [][2]float64{{0.0, 0.0}, {1.0, -1.0}}, false, nil)
	slice.Path("Armijo line", [][2]float64{{0.0, 0.0}, {1.0, -sufficient}}, false, "frontier")
	t.Legend("frontier", "Armijo line")
	t.Legend("done", "Accepted step")
	t.Note("Lower is better. Each step goes downhill; the slice below shows the function along that direction")
	chart := t.Plot("value", []string{"value"}, "step", "value")
	start := [2]float64{input.Get("start").At(0).Float(), input.Get("start").At(1).Float()}
	descend(landscape, slice, chart, t, s, start, input.Get("first_step").Float(), sufficient,
		input.Get("tolerance").Float(), input.Get("max_steps").Int())
}
