// Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone.
package neldermead

import (
	"strconv"

	"algoviz"
)

// surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)². The first
// three terms make a tilted bowl; the last bends its floor into a curved valley along y = x².
type surface struct {
	cx, cy, a, b, c, bend float64
}

const (
	reflect  = 1.0 // the reflected point is as far beyond the centroid as the worst corner is before it
	expand   = 2.0 // an expansion goes twice as far
	contract = 0.5 // a contraction goes half as far
	shrink   = 0.5 // a shrink halves every corner's distance to the best one
)

// value is the function to minimise. Lower is better.
func value(s surface, x, y float64) float64 {
	dx := x - s.cx
	dy := y - s.cy
	ridge := y - x*x
	return s.a*dx*dx + s.b*dy*dy + s.c*dx*dy + s.bend*ridge*ridge
}

// ranking orders the corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher.
func ranking(values [3]float64) [3]int {
	order := [3]int{0, 1, 2}
	for i := 1; i < 3; i++ {
		for k := i; k > 0 && values[order[k]] < values[order[k-1]]; k-- {
			order[k], order[k-1] = order[k-1], order[k]
		}
	}
	return order
}

func triangle(xs, ys [3]float64) [][2]float64 {
	return [][2]float64{{xs[0], ys[0]}, {xs[1], ys[1]}, {xs[2], ys[2]}}
}

// nelderMead improves the triangle until its corners' values differ by less than the tolerance. Returns
// the best corner.
func nelderMead(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, s surface, start [3][2]float64,
	tolerance float64, maxIterations int) (float64, float64) {
	var xs, ys, values [3]float64
	var corners [3]int
	for k := 0; k < 3; k++ {
		xs[k] = start[k][0]
		ys[k] = start[k][1]
		corners[k] = plane.AddPoint(xs[k], ys[k], "ABC"[k:k+1], "dot")
		plane.Probe(corners[k])
		values[k] = value(s, xs[k], ys[k])
	}
	plane.Path("simplex", triangle(xs, ys), true, nil)
	roles := [3]string{"idle", "idle", "idle"}
	evaluations := 3

	for iteration := 0; iteration <= maxIterations; iteration++ {
		rank := ranking(values)
		best := rank[0]
		middle := rank[1]
		worst := rank[2]
		// Colour the best and the worst corner, changing only the marks that are out of date.
		who := [3]int{best, middle, worst}
		wanted := [3]string{"done", "idle", "active"}
		for k := 0; k < 3; k++ {
			if roles[who[k]] != wanted[k] {
				roles[who[k]] = wanted[k]
				plane.Mark(corners[who[k]], wanted[k])
			}
		}
		chart.Add("best value", float64(iteration), values[best])
		if values[worst]-values[best] < tolerance {
			t.Note("The corners' values agree to within the tolerance: the triangle has closed in on a minimum")
			break
		}
		if iteration == maxIterations {
			t.Note("Reached the iterations limit, " + strconv.Itoa(maxIterations))
			break
		}
		t.Set("iteration", iteration+1)

		// Everything happens on the line from the worst corner through the centroid of the other two.
		ox := (xs[best] + xs[middle]) / 2.0
		oy := (ys[best] + ys[middle]) / 2.0
		rx := ox + reflect*(ox-xs[worst])
		ry := oy + reflect*(oy-ys[worst])
		reflected := plane.AddPoint(rx, ry, "reflect", "diamond")
		plane.Probe(reflected)
		reflectedValue := value(s, rx, ry)
		evaluations++
		trials := []int{reflected}
		newX := rx
		newY := ry
		newValue := reflectedValue
		move := "reflect"

		if reflectedValue < values[best] {
			// Better than every corner: this direction is good, so try going twice as far.
			ex := ox + expand*(rx-ox)
			ey := oy + expand*(ry-oy)
			expanded := plane.AddPoint(ex, ey, "expand", "diamond")
			plane.Probe(expanded)
			expandedValue := value(s, ex, ey)
			evaluations++
			trials = append(trials, expanded)
			if expandedValue < reflectedValue {
				plane.Mark(reflected, "rejected")
				newX = ex
				newY = ey
				newValue = expandedValue
				move = "expand"
			} else {
				plane.Mark(expanded, "rejected")
			}
		} else if reflectedValue >= values[middle] {
			// No better than the middle corner: the step was too long. Try a point between.
			var cx, cy, toBeat float64
			if reflectedValue < values[worst] {
				cx = ox + contract*(rx-ox) // outside: halfway out towards the reflected point
				cy = oy + contract*(ry-oy)
				toBeat = reflectedValue
			} else {
				cx = ox + contract*(xs[worst]-ox) // inside: halfway back towards the worst corner
				cy = oy + contract*(ys[worst]-oy)
				toBeat = values[worst]
			}
			contracted := plane.AddPoint(cx, cy, "contract", "diamond")
			plane.Probe(contracted)
			contractedValue := value(s, cx, cy)
			evaluations++
			trials = append(trials, contracted)
			plane.Mark(reflected, "rejected")
			if contractedValue < toBeat {
				newX = cx
				newY = cy
				newValue = contractedValue
				move = "contract"
			} else {
				plane.Mark(contracted, "rejected")
				move = "shrink"
			}
		}

		t.Set("move", move)
		if move == "shrink" {
			// Nothing on the line helps: pull both other corners halfway towards the best one.
			plane.RemoveAll(trials)
			for _, k := range []int{middle, worst} {
				xs[k] = xs[best] + shrink*(xs[k]-xs[best])
				ys[k] = ys[best] + shrink*(ys[k]-ys[best])
				plane.Move(corners[k], xs[k], ys[k])
				plane.Probe(corners[k])
				values[k] = value(s, xs[k], ys[k])
				evaluations++
			}
		} else {
			// The worst corner jumps to the accepted point.
			xs[worst] = newX
			ys[worst] = newY
			values[worst] = newValue
			plane.Move(corners[worst], newX, newY)
			plane.RemoveAll(trials)
		}
		plane.Path("simplex", triangle(xs, ys), true, nil)
		t.Set("evaluations", evaluations)
	}

	best := ranking(values)[0]
	plane.Mark(corners[best], "path")
	return xs[best], ys[best]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shape := input.Get("surface")
	s := surface{shape.At(0).Float(), shape.At(1).Float(), shape.At(2).Float(),
		shape.At(3).Float(), shape.At(4).Float(), shape.At(5).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return value(s, x, y) }, false)
	t.Legend("done", "Best corner")
	t.Legend("active", "Worst corner")
	t.Note("Lower is better. The method sees only values at points, never a slope")
	chart := t.Plot("progress", []string{"best value"}, "iteration", "value")
	var start [3][2]float64
	for k := 0; k < 3; k++ {
		start[k] = [2]float64{input.Get("start").At(k).At(0).Float(), input.Get("start").At(k).At(1).Float()}
	}
	nelderMead(plane, chart, t, s, start, input.Get("tolerance").Float(), input.Get("max_iterations").Int())
}
