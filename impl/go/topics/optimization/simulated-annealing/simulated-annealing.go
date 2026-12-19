// Simulated annealing: a random walk that always accepts a rise and, while it is hot, often
// accepts a drop.
package simulatedannealing

import (
	"algoviz"
	"algoviz/fmath"
)

type hill struct {
	cx, cy, tall, wide float64
}

// height is the landscape: a sum of smooth hills. This is what the walker tries to raise.
func height(hills []hill, x, y float64) float64 {
	total := 0.0
	for _, h := range hills {
		dx := x - h.cx
		dy := y - h.cy
		total += h.tall * fmath.Exp(-(dx*dx+dy*dy)/(2.0*h.wide*h.wide))
	}
	return total
}

// simulatedAnnealing walks for steps proposals, cooling after each one, and returns the highest
// position visited.
func simulatedAnnealing(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, hills []hill,
	startX, startY, spread, temperature, cooling float64, steps int, prng *algoviz.Prng) (float64, float64) {
	x, y := startX, startY
	here := height(hills, x, y)
	walker := plane.AddPoint(x, y, "walker", "dot")
	plane.Probe(walker)
	plane.Path("trail", [][2]float64{{x, y}}, false, nil)
	bestX, bestY := x, y
	bestHeight := here
	t.Set("best height", bestHeight)
	chart.Add("height", 0, here)
	chart.Add("heat", 0, temperature)
	drops := 0

	for step := 1; step <= steps; step++ {
		// Propose a random position near the walker, kept on the map.
		newX := min(max(x+prng.NextGaussian()*spread, plane.XMin()), plane.XMax())
		newY := min(max(y+prng.NextGaussian()*spread, plane.YMin()), plane.YMax())
		proposal := plane.AddPoint(newX, newY, "proposal", "dot")
		plane.Probe(proposal)
		there := height(hills, newX, newY)

		// A rise is always accepted. A drop is accepted with a probability that shrinks
		// as the drop gets deeper and as the temperature falls.
		accepted := there >= here
		if !accepted && prng.NextDouble() < fmath.Exp(-(here-there)/temperature) {
			accepted = true
			drops++
			t.Set("drops accepted", drops)
		}
		if accepted {
			x, y = newX, newY
			here = there
			plane.Move(walker, x, y)
			plane.Extend("trail", x, y)
		} else {
			plane.Mark(proposal, "rejected")
		}
		plane.Remove(proposal)

		if here > bestHeight {
			bestX, bestY = x, y
			bestHeight = here
			t.Set("best height", bestHeight)
		}
		temperature = temperature * cooling
		chart.Add("height", float64(step), here)
		chart.Add("heat", float64(step), temperature)
	}

	// The answer is the best position seen, which need not be where the walker stopped.
	if here < bestHeight {
		t.Note("Return to the best position seen")
		plane.Move(walker, bestX, bestY)
	}
	plane.Mark(walker, "path")
	return bestX, bestY
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var hills []hill
	for _, h := range input.Get("hills").Items() {
		hills = append(hills, hill{h.At(0).Float(), h.At(1).Float(), h.At(2).Float(), h.At(3).Float()})
	}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(33, 33, func(x, y float64) float64 { return height(hills, x, y) }, true)
	chart := t.Plot("progress", []string{"height", "heat"}, "step", nil)
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	start := input.Get("start")
	simulatedAnnealing(plane, chart, t, hills, start.At(0).Float(), start.At(1).Float(), input.Get("spread").Float(),
		input.Get("temperature").Float(), input.Get("cooling").Float(), input.Get("steps").Int(), prng)
}
