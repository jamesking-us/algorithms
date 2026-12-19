// Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.
//
// Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
// near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
// Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
// warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).
package learningrateschedule

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴: a long valley along x whose
// walls (the dy⁴ term) get steeper the further out you are.
type surface struct {
	cx, cy, a, b, q float64
}

func surfaceFrom(spec algoviz.JSON) surface {
	return surface{spec.At(0).Float(), spec.At(1).Float(), spec.At(2).Float(), spec.At(3).Float(), spec.At(4).Float()}
}

// value is the function to minimise. Lower is better.
func (s surface) value(x, y float64) float64 {
	dx := x - s.cx
	dy := y - s.cy
	return s.a*dx*dx + s.b*dy*dy + s.q*dy*dy*dy*dy
}

// gradient is the slope at a position: how fast the value rises along x and along y.
func (s surface) gradient(x, y float64) (float64, float64) {
	dx := x - s.cx
	dy := y - s.cy
	return 2.0 * s.a * dx, 2.0*s.b*dy + 4.0*s.q*dy*dy*dy
}

// trailColours: the trail of each schedule is drawn in the colour its line has on the charts.
var trailColours = []string{"tree", "active", "done", "pivot"}

// rateAt is the learning rate a schedule gives at a step (steps are numbered from 1).
func rateAt(schedule string, step, steps int, peak float64, warmup int) float64 {
	switch schedule {
	case "constant":
		return peak
	case "step decay":
		// Cut to 30% at one third of the run and again at two thirds.
		if 3*step > 2*steps {
			return peak * 0.09
		}
		if 3*step > steps {
			return peak * 0.3
		}
		return peak
	}
	if step <= warmup {
		return peak * float64(step) / float64(warmup) // climbing in equal steps to the peak
	}
	if schedule == "warm-up" {
		return peak
	}
	// "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
	progress := float64(step-warmup) / float64(steps-warmup)
	return peak * 0.5 * (1.0 + fmath.Cos(fmath.Pi*progress))
}

// isDrawn says whether a step's rate goes on the chart: the first and last steps, both ends of every flat
// stretch, a peak, and every every-th step of a slope. That is enough to draw each schedule's true shape.
func isDrawn(schedule string, step, steps int, peak float64, warmup, every int) bool {
	if step == 1 || step == steps {
		return true
	}
	here := rateAt(schedule, step, steps, peak, warmup)
	before := rateAt(schedule, step-1, steps, peak, warmup)
	after := rateAt(schedule, step+1, steps, peak, warmup)
	if here == before && here == after {
		return false
	}
	if here == before || here == after {
		return true
	}
	if here > before && here > after {
		return true
	}
	return step%every == 0
}

func clamp(value, low, high float64) float64 {
	if value < low {
		return low
	}
	if value > high {
		return high
	}
	return value
}

// walker is one run of gradient descent with momentum.
type walker struct {
	x, y     float64
	vx, vy   float64
	momentum float64
}

func (w *walker) step(gx, gy, rate float64, plane *algoviz.Plane) {
	w.vx = w.momentum*w.vx - rate*gx
	w.vy = w.momentum*w.vy - rate*gy
	// A step that would leave the map stops at its edge.
	w.x = clamp(w.x+w.vx, plane.XMin(), plane.XMax())
	w.y = clamp(w.y+w.vy, plane.YMin(), plane.YMax())
}

// perMille is a value in thousandths, rounded, so that small values can be read.
func perMille(x float64) int {
	return int(x*1000.0 + 0.5)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	s := surfaceFrom(input.Get("surface"))
	schedules := input.Get("schedules").Strs()
	steps := input.Get("steps").Int()
	peak := input.Get("peak").Float()
	warmup := input.Get("warmup").Int()
	every := input.Get("every").Int()
	noiseSize := input.Get("noise").Float()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	// The same noise for every schedule: one pair of numbers per step.
	noise := make([][2]float64, steps)
	for n := 0; n < steps; n++ {
		nx := prng.NextGaussian()
		ny := prng.NextGaussian()
		noise[n] = [2]float64{noiseSize * nx, noiseSize * ny}
	}

	plane := t.Plane("valley", input.Get("plane"))
	plane.SetField(33, 33, s.value, false)
	rates := t.Plot("rate", schedules, "step", "learning rate")
	t.Set("peak rate", peak)
	// What each schedule will do to the rate, drawn in full before any walk starts.
	for _, name := range schedules {
		for step := 1; step <= steps; step++ {
			if isDrawn(name, step, steps, peak, warmup, every) {
				rates.Add(name, float64(step), rateAt(name, step, steps, peak, warmup))
			}
		}
	}
	chart := t.Plot("value", schedules, "step", "value")

	count := len(schedules)
	startX := input.Get("start").At(0).Float()
	startY := input.Get("start").At(1).Float()
	var walkers []*walker
	points := make([]int, count)
	for k := 0; k < count; k++ {
		w := &walker{x: startX, y: startY, momentum: input.Get("momentum").Float()}
		point := plane.AddPoint(w.x, w.y, schedules[k], "dot")
		plane.Group(point, k)
		plane.Path(schedules[k], [][2]float64{{w.x, w.y}}, false, trailColours[k%4])
		chart.Add(schedules[k], 0, s.value(w.x, w.y))
		walkers = append(walkers, w)
		points[k] = point
	}

	tail := 1 // the last fifth of the run, where a good schedule has settled
	if steps >= 5 {
		tail = steps / 5
	}
	tailTotal := make([]float64, count)
	worst := make([]float64, count) // the highest value each run reaches after the start
	for step := 1; step <= steps; step++ {
		shown := step%every == 0 || step == steps
		if shown {
			t.Set("step", step)
		}
		for k := 0; k < count; k++ {
			w := walkers[k]
			rate := rateAt(schedules[k], step, steps, peak, warmup)
			gx, gy := s.gradient(w.x, w.y)
			w.step(gx+noise[step-1][0], gy+noise[step-1][1], rate, plane)
			height := s.value(w.x, w.y)
			if height > worst[k] {
				worst[k] = height
			}
			if step > steps-tail {
				tailTotal[k] += height
			}
			if shown {
				plane.Move(points[k], w.x, w.y)
				plane.Extend(schedules[k], w.x, w.y)
				chart.Add(schedules[k], float64(step), height)
			}
		}
	}

	startHeight := s.value(startX, startY)
	for k := 0; k < count; k++ {
		t.Set(schedules[k]+": highest value x 1000", perMille(worst[k]))
		t.Set(schedules[k]+": mean value at the end x 1000", perMille(tailTotal[k]/float64(tail)))
	}
	// A run is "thrown" if it ever climbs to more than twice the value it started at.
	var threw, kept []string
	explained := true // whether every thrown run started at the peak rate and every other run started below it
	for k := 0; k < count; k++ {
		atPeak := rateAt(schedules[k], 1, steps, peak, warmup) == peak
		if worst[k] > 2.0*startHeight {
			threw = append(threw, schedules[k])
			explained = explained && atPeak
		} else {
			kept = append(kept, schedules[k])
			explained = explained && !atPeak
		}
	}
	switch {
	case len(threw) > 0 && len(kept) > 0 && explained:
		t.Note("Starting at the peak rate, the first steps overshoot the steep walls (" + strings.Join(threw, ", ") +
			"); starting small, they do not (" + strings.Join(kept, ", ") + ")")
	case len(threw) > 0 && len(kept) > 0:
		t.Note("Thrown to more than twice the starting value: " + strings.Join(threw, ", ") + ". Not thrown: " +
			strings.Join(kept, ", "))
	case len(threw) > 0:
		t.Note("Every run here is thrown to more than twice its starting value")
	default:
		t.Note("No run is thrown above twice its starting value")
	}
	best := 0
	for k := 0; k < count; k++ {
		if tailTotal[k] < tailTotal[best] {
			best = k
		}
	}
	if count > 1 {
		t.Note("Over the last " + strconv.Itoa(tail) + " steps, " + schedules[best] + " stays lowest: " +
			strconv.Itoa(perMille(tailTotal[best]/float64(tail))) + " thousandths on average")
	}
}
