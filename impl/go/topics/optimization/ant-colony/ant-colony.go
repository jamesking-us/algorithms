// Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours.
package antcolony

import (
	"math"

	"algoviz"
)

// roadLengths is the straight-line distance between every pair of cities.
func roadLengths(xs, ys []float64) [][]float64 {
	n := len(xs)
	length := make([][]float64, n)
	for i := 0; i < n; i++ {
		length[i] = make([]float64, n)
		for j := 0; j < n; j++ {
			dx := xs[i] - xs[j]
			dy := ys[i] - ys[j]
			length[i][j] = math.Sqrt(dx*dx + dy*dy)
		}
	}
	return length
}

// power is the base multiplied by itself exponent times. The exponents here are small whole numbers.
func power(base float64, exponent int) float64 {
	result := 1.0
	for k := 0; k < exponent; k++ {
		result *= base
	}
	return result
}

// tourLength is the length of a round trip through the cities in the order given.
func tourLength(length [][]float64, tour []int) float64 {
	total := 0.0
	for k := range tour {
		total += length[tour[k]][tour[(k+1)%len(tour)]]
	}
	return total
}

// route is the positions of a tour's cities, in the order it visits them.
func route(xs, ys []float64, tour []int) [][2]float64 {
	var positions [][2]float64
	for _, city := range tour {
		positions = append(positions, [2]float64{xs[city], ys[city]})
	}
	return positions
}

// buildTour is one ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal.
func buildTour(plane *algoviz.Plane, cities []int, length, pheromone [][]float64, alpha, beta int,
	prng *algoviz.Prng) []int {
	n := len(cities)
	current := prng.NextInt(n)
	visited := make([]bool, n)
	visited[current] = true
	tour := []int{current}
	plane.Mark(cities[current], "active")
	plane.Path("ant tour", [][2]float64{{plane.X(cities[current]), plane.Y(cities[current])}}, false, "frontier")

	for len(tour) < n {
		// The appeal of a road is the strength of its trail to the power alpha
		// times its nearness (one over its length) to the power beta.
		appeal := make([]float64, n)
		total := 0.0
		for city := 0; city < n; city++ {
			if !visited[city] {
				trail := power(pheromone[current][city], alpha)
				nearness := power(1.0/length[current][city], beta)
				appeal[city] = trail * nearness
				total += appeal[city]
			}
		}

		// Spin a wheel on which every city still to visit has a slice as wide as its appeal.
		spin := prng.NextDouble() * total
		chosen := -1
		for city := 0; city < n; city++ {
			if !visited[city] {
				chosen = city
				spin -= appeal[city]
				if spin < 0.0 {
					break
				}
			}
		}

		visited[chosen] = true
		tour = append(tour, chosen)
		current = chosen
		plane.Mark(cities[current], "active")
		plane.Extend("ant tour", plane.X(cities[current]), plane.Y(cities[current]))
	}

	plane.MarkAll(cities, "idle")
	return tour
}

// trailNear is, for the picture only, the strongest trail that passes near a position, fading away from
// its road.
func trailNear(xs, ys []float64, pheromone [][]float64, x, y float64) float64 {
	reach := 0.045 // how far from a road its trail is still drawn
	strongest := 0.0
	n := len(xs)
	for i := 0; i < n; i++ {
		for j := i + 1; j < n; j++ {
			// How far along the road from i to j is the place on it nearest to (x, y)?
			roadX := xs[j] - xs[i]
			roadY := ys[j] - ys[i]
			along := ((x-xs[i])*roadX + (y-ys[i])*roadY) / (roadX*roadX + roadY*roadY)
			if along < 0.0 {
				along = 0.0
			}
			if along > 1.0 {
				along = 1.0
			}
			dx := x - (xs[i] + along*roadX)
			dy := y - (ys[i] + along*roadY)
			shown := pheromone[i][j] * (1.0 - (dx*dx+dy*dy)/(reach*reach))
			if shown > strongest {
				strongest = shown
			}
		}
	}
	return math.Floor(strongest*100.0) / 100.0 // hundredths are plenty for a picture
}

// antColony returns the shortest tour any ant found, and its length. The cities must all be in different places.
func antColony(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, cities []int, ants, iterations,
	alpha, beta int, evaporation, deposit float64, prng *algoviz.Prng) ([]int, float64) {
	n := len(cities)
	xs := make([]float64, n)
	ys := make([]float64, n)
	for k := 0; k < n; k++ {
		xs[k] = plane.X(cities[k])
		ys[k] = plane.Y(cities[k])
	}
	length := roadLengths(xs, ys)
	pheromone := make([][]float64, n)
	for i := range pheromone {
		pheromone[i] = make([]float64, n)
		for j := range pheromone[i] {
			pheromone[i][j] = 1.0 // every road starts with the same trail
		}
	}
	plane.SetField(49, 49, func(x, y float64) float64 { return trailNear(xs, ys, pheromone, x, y) }, false)
	var bestTour []int
	bestLength := 0.0

	for iteration := 1; iteration <= iterations; iteration++ {
		t.Set("iteration", iteration)
		var tours [][]int
		var lengths []float64
		total := 0.0
		for ant := 0; ant < ants; ant++ {
			if iteration > 1 {
				t.Pause() // after the first iteration only the finished tour is shown
			}
			tour := buildTour(plane, cities, length, pheromone, alpha, beta, prng)
			t.Resume()
			travelled := tourLength(length, tour)
			plane.Path("ant tour", route(xs, ys, tour), true, "frontier")
			t.Set("tour length", travelled)
			if len(bestTour) == 0 || travelled < bestLength {
				bestTour = tour
				bestLength = travelled
				plane.Path("best tour", route(xs, ys, tour), true, "path")
				t.Set("best length", bestLength)
			}
			tours = append(tours, tour)
			lengths = append(lengths, travelled)
			total += travelled
		}

		// Every trail fades a little, then each ant strengthens the roads of its own tour:
		// the shorter the tour, the more it lays down.
		kept := 1.0 - evaporation
		for i := 0; i < n; i++ {
			for j := 0; j < n; j++ {
				pheromone[i][j] *= kept
			}
		}
		for ant := 0; ant < ants; ant++ {
			for k := 0; k < n; k++ {
				a := tours[ant][k]
				b := tours[ant][(k+1)%n]
				pheromone[a][b] += deposit / lengths[ant]
				pheromone[b][a] = pheromone[a][b]
			}
		}
		plane.SetField(49, 49, func(x, y float64) float64 { return trailNear(xs, ys, pheromone, x, y) }, false)
		chart.Add("best", float64(iteration), bestLength)
		chart.Add("mean", float64(iteration), total/float64(ants))
		if iteration == 1 && iterations > 1 {
			t.Note("That iteration showed every choice. From here on each ant's finished tour is drawn in one step")
		}
	}

	plane.Path("ant tour", nil, false, nil)
	return bestTour, bestLength
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("map", input.Get("plane"))
	var cities []int
	for _, city := range input.Get("cities").Items() {
		cities = append(cities, plane.AddPoint(city.Get("x").Float(), city.Get("y").Float(), city.Get("label").Str(), "dot"))
	}
	chart := t.Plot("length", []string{"best", "mean"}, "iteration", "tour length")
	antColony(plane, chart, t, cities, input.Get("ants").Int(), input.Get("iterations").Int(),
		input.Get("alpha").Int(), input.Get("beta").Int(), input.Get("evaporation").Float(),
		input.Get("deposit").Float(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
