// Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members.
package differentialevolution

import (
	"slices"

	"algoviz"
	"algoviz/fmath"
)

// surface is a surface. With dx and dy measured from (cx, cy),
// f = a·dx² + b·dy² + ripple·(2 − cos(frequency·dx) − cos(frequency·dy)).
// It is a bowl with its lowest point, 0, at (cx, cy); a positive ripple adds a grid of dips to it.
type surface struct {
	cx, cy, a, b, ripple, frequency float64
}

// value is the function to minimise. Lower is better.
func value(s surface, x, y float64) float64 {
	dx := x - s.cx
	dy := y - s.cy
	bowl := s.a*dx*dx + s.b*dy*dy
	dips := 2.0 - fmath.Cos(s.frequency*dx) - fmath.Cos(s.frequency*dy)
	return bowl + s.ripple*dips
}

// pickDonors picks three different members of the population, none of them the target.
func pickDonors(prng *algoviz.Prng, size, target int) (int, int, int) {
	var donors []int
	for len(donors) < 3 {
		candidate := prng.NextInt(size)
		if candidate != target && !slices.Contains(donors, candidate) {
			donors = append(donors, candidate)
		}
	}
	return donors[0], donors[1], donors[2]
}

// lowest is the index of the smallest value; the earliest one if several are equal.
func lowest(values []float64) int {
	best := 0
	for i := 1; i < len(values); i++ {
		if values[i] < values[best] {
			best = i
		}
	}
	return best
}

// record adds this generation's best and mean value to the chart.
func record(chart *algoviz.Plot, t *algoviz.Tracer, generation int, values []float64) {
	total := 0.0
	for _, v := range values {
		total += v
	}
	best := values[lowest(values)]
	chart.Add("best", float64(generation), best)
	chart.Add("mean", float64(generation), total/float64(len(values)))
	t.Set("best value", best)
}

// differentialEvolution returns the best position found. The population needs at least four members.
//
// A member that is replaced moves at once, so later trials in the same generation already use it.
// The first detailed generations are traced step by step; after that only the moves are.
func differentialEvolution(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, s surface,
	size, generations int, weight, crossover float64, detailed int, prng *algoviz.Prng) (float64, float64) {
	var members []int
	var values []float64
	for k := 0; k < size; k++ {
		x := plane.XMin() + prng.NextDouble()*(plane.XMax()-plane.XMin())
		y := plane.YMin() + prng.NextDouble()*(plane.YMax()-plane.YMin())
		member := plane.Add(x, y)
		plane.Probe(member)
		members = append(members, member)
		values = append(values, value(s, x, y))
	}
	record(chart, t, 0, values)

	for generation := 1; generation <= generations; generation++ {
		t.Set("generation", generation)
		for target := 0; target < size; target++ {
			if generation > detailed {
				t.Pause() // the steps below still happen, but are no longer recorded
			}
			plane.Mark(members[target], "active")
			base, first, second := pickDonors(prng, size, target)

			// Mutation: start from one donor and add a scaled copy of the step between the other two.
			baseX := plane.X(members[base])
			baseY := plane.Y(members[base])
			firstX := plane.X(members[first])
			firstY := plane.Y(members[first])
			secondX := plane.X(members[second])
			secondY := plane.Y(members[second])
			mutantX := baseX + weight*(firstX-secondX)
			mutantY := baseY + weight*(firstY-secondY)
			plane.Path("difference", [][2]float64{{secondX, secondY}, {firstX, firstY}}, false, nil)
			plane.Path("mutation", [][2]float64{{baseX, baseY}, {mutantX, mutantY}}, false, "active")

			// Crossover: the trial takes each coordinate from the mutant with probability
			// crossover, and otherwise from the target. One coordinate, chosen at random,
			// always comes from the mutant, so the trial is never a copy of the target.
			forced := prng.NextInt(2)
			chanceX := prng.NextDouble()
			chanceY := prng.NextDouble()
			trialX := plane.X(members[target])
			if forced == 0 || chanceX < crossover {
				trialX = mutantX
			}
			trialY := plane.Y(members[target])
			if forced == 1 || chanceY < crossover {
				trialY = mutantY
			}
			// A trial that would leave the map is held at its edge.
			trialX = min(max(trialX, plane.XMin()), plane.XMax())
			trialY = min(max(trialY, plane.YMin()), plane.YMax())
			trial := plane.AddPoint(trialX, trialY, "trial", "dot")
			plane.Probe(trial)
			trialValue := value(s, trialX, trialY)
			plane.Remove(trial)
			plane.Mark(members[target], "idle")
			t.Resume()

			// Selection: the target moves to the trial's position if that is at least as good.
			if trialValue <= values[target] {
				plane.Move(members[target], trialX, trialY)
				values[target] = trialValue
			}
		}

		if generation == min(detailed, generations) {
			plane.Path("difference", nil, false, nil)
			plane.Path("mutation", nil, false, nil)
			if generations > detailed {
				t.Note("Later generations repeat these steps. From here on only the members that move are shown")
			}
		}
		record(chart, t, generation, values)
	}

	best := lowest(values)
	plane.Mark(members[best], "path")
	return plane.X(members[best]), plane.Y(members[best])
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shape := input.Get("surface")
	s := surface{shape.At(0).Float(), shape.At(1).Float(), shape.At(2).Float(),
		shape.At(3).Float(), shape.At(4).Float(), shape.At(5).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return value(s, x, y) }, false)
	t.Note("Lower is better: the population is looking for the lowest ground")
	chart := t.Plot("value", []string{"best", "mean"}, "generation", "value")
	differentialEvolution(plane, chart, t, s, input.Get("population").Int(),
		input.Get("generations").Int(), input.Get("weight").Float(), input.Get("crossover").Float(),
		input.Get("detailed_generations").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
