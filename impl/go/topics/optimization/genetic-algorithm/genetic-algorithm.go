// A genetic algorithm: breed a population of candidate answers towards the top of a landscape.
package geneticalgorithm

import (
	"algoviz"
	"algoviz/fmath"
)

// hill is one hill of the landscape: its centre, its height and how wide it spreads.
type hill struct {
	cx, cy, tall, wide float64
}

// height is the landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise.
func height(hills []hill, x, y float64) float64 {
	total := 0.0
	for _, h := range hills {
		dx := x - h.cx
		dy := y - h.cy
		total += h.tall * fmath.Exp(-(dx*dx+dy*dy)/(2.0*h.wide*h.wide))
	}
	return total
}

// fittest is the index of the largest fitness; the earliest one if several are equal.
func fittest(fitness []float64) int {
	best := 0
	for i := 1; i < len(fitness); i++ {
		if fitness[i] > fitness[best] {
			best = i
		}
	}
	return best
}

// tournament is selection: pick two individuals at random and return the fitter one.
func tournament(plane *algoviz.Plane, prng *algoviz.Prng, population []int, fitness []float64) int {
	a := prng.NextInt(len(population))
	b := prng.NextInt(len(population))
	plane.Pair(population[a], population[b])
	winner := b
	if fitness[a] >= fitness[b] {
		winner = a
	}
	plane.Mark(population[winner], "active")
	return winner
}

// mutate is mutation: now and then, nudge a gene by a random amount. The result stays within bounds.
func mutate(prng *algoviz.Prng, gene, rate, spread, low, high float64) float64 {
	if prng.NextDouble() < rate {
		gene += prng.NextGaussian() * spread
	}
	return min(max(gene, low), high)
}

// record adds this generation's best and mean fitness to the chart.
func record(chart *algoviz.Plot, t *algoviz.Tracer, generation int, fitness []float64) {
	total := 0.0
	for _, value := range fitness {
		total += value
	}
	best := fitness[fittest(fitness)]
	chart.Add("best", float64(generation), best)
	chart.Add("mean", float64(generation), total/float64(len(fitness)))
	t.Set("best fitness", best)
}

// geneticAlgorithm returns the best position found. An individual's two genes are its x and y.
func geneticAlgorithm(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, hills []hill,
	size, generations int, rate, spread float64, prng *algoviz.Prng) (float64, float64) {
	var population []int
	var fitness []float64
	for k := 0; k < size; k++ {
		x := plane.XMin() + prng.NextDouble()*(plane.XMax()-plane.XMin())
		y := plane.YMin() + prng.NextDouble()*(plane.YMax()-plane.YMin())
		individual := plane.Add(x, y)
		plane.Probe(individual)
		population = append(population, individual)
		fitness = append(fitness, height(hills, x, y))
	}
	record(chart, t, 0, fitness)

	for generation := 1; generation <= generations; generation++ {
		t.Set("generation", generation)
		// Elitism: the best individual passes to the next generation unchanged.
		elite := fittest(fitness)
		child := plane.Add(plane.X(population[elite]), plane.Y(population[elite]))
		plane.Mark(child, "frontier")
		children := []int{child}
		childFitness := []float64{fitness[elite]}

		for len(children) < size {
			first := tournament(plane, prng, population, fitness)
			second := tournament(plane, prng, population, fitness)
			// Crossover: each gene comes from one parent or the other.
			xParent := second
			if prng.NextInt(2) == 0 {
				xParent = first
			}
			yParent := second
			if prng.NextInt(2) == 0 {
				yParent = first
			}
			x := plane.X(population[xParent])
			y := plane.Y(population[yParent])
			child = plane.Add(x, y)
			plane.Mark(child, "frontier")
			mutatedX := mutate(prng, x, rate, spread, plane.XMin(), plane.XMax())
			mutatedY := mutate(prng, y, rate, spread, plane.YMin(), plane.YMax())
			if mutatedX != x || mutatedY != y {
				plane.Move(child, mutatedX, mutatedY)
			}
			plane.Probe(child)
			children = append(children, child)
			childFitness = append(childFitness, height(hills, mutatedX, mutatedY))
			plane.Mark(population[first], "idle")
			plane.Mark(population[second], "idle")
		}

		// The children replace their parents.
		plane.RemoveAll(population)
		plane.MarkAll(children, "idle")
		population = children
		fitness = childFitness
		record(chart, t, generation, fitness)
	}

	best := fittest(fitness)
	plane.Mark(population[best], "path")
	return plane.X(population[best]), plane.Y(population[best])
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var hills []hill
	for _, h := range input.Get("hills").Items() {
		hills = append(hills, hill{h.At(0).Float(), h.At(1).Float(), h.At(2).Float(), h.At(3).Float()})
	}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(33, 33, func(x, y float64) float64 { return height(hills, x, y) }, true)
	chart := t.Plot("fitness", []string{"best", "mean"}, "generation", "fitness")
	geneticAlgorithm(plane, chart, t, hills, input.Get("population").Int(), input.Get("generations").Int(),
		input.Get("mutation_rate").Float(), input.Get("mutation_spread").Float(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
