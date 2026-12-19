// 2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps.
package twoopt

import (
	"slices"
	"strconv"

	"algoviz"
)

// margin: an exchange must save more than rounding error. Without this margin two tours of equal length
// could be exchanged for one another for ever.
const margin = 1e-9

// name gives city names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// squareRoot is the square root by Newton's iteration.
//
// A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
// Newton's iteration is written out, with a fixed number of steps, so that all four languages of
// this site compute exactly the same lengths. In your own code, call math.Sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for step := 0; step < 40; step++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// distances is the straight-line distance between every two of the cities 0..cities-1, worked out once.
func distances(plane *algoviz.Plane, cities int) [][]float64 {
	table := make([][]float64, cities)
	for a := 0; a < cities; a++ {
		table[a] = make([]float64, cities)
		for b := 0; b < cities; b++ {
			dx := plane.X(b) - plane.X(a)
			dy := plane.Y(b) - plane.Y(a)
			table[a][b] = squareRoot(dx*dx + dy*dy)
		}
	}
	return table
}

// tourLength is the length of the closed tour: every leg, and the leg from the last city back to the first.
func tourLength(tour []int, distance [][]float64) float64 {
	total := 0.0
	for i := range tour {
		total += distance[tour[i]][tour[(i+1)%len(tour)]]
	}
	return total
}

// edge gives the two ends of the leg from a to b, for drawing it.
func edge(plane *algoviz.Plane, a, b int) [][2]float64 {
	return [][2]float64{{plane.X(a), plane.Y(a)}, {plane.X(b), plane.Y(b)}}
}

// route says where the cities of the tour are, in the order they are visited.
func route(plane *algoviz.Plane, tour []int) [][2]float64 {
	var positions [][2]float64
	for _, city := range tour {
		positions = append(positions, [2]float64{plane.X(city), plane.Y(city)})
	}
	return positions
}

// record adds the tour's length after this many exchanges to the chart.
func record(chart *algoviz.Plot, t *algoviz.Tracer, exchanges int, length float64) {
	chart.Add("length", float64(exchanges), length)
	t.Set("tour length", length)
}

// twoOpt shortens the tour in place until no exchange of two edges shortens it further.
func twoOpt(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, tour []int, distance [][]float64) {
	n := len(tour)
	exchanges := 0
	record(chart, t, exchanges, tourLength(tour, distance))
	sweep := 0
	improved := true
	for improved {
		improved = false
		sweep++
		t.Set("sweep", sweep)
		for i := 0; i < n-2; i++ {
			plane.Path("first edge", edge(plane, tour[i], tour[i+1]), false, "active")
			for j := i + 2; j < n; j++ {
				if i == 0 && j == n-1 {
					continue // these two edges meet at the first city: there is nothing to exchange
				}
				a := tour[i]
				b := tour[i+1]
				c := tour[j]
				d := tour[(j+1)%n]
				plane.Path("second edge", edge(plane, c, d), false, "active")
				// Replace the edges a-b and c-d by a-c and b-d: is that shorter?
				saving := distance[a][b] + distance[c][d] - (distance[a][c] + distance[b][d])
				if saving > margin {
					// The exchange reverses the part of the tour from b to c.
					slices.Reverse(tour[i+1 : j+1])
					improved = true
					exchanges++
					plane.Path("tour", route(plane, tour), true, nil)
					plane.Path("first edge", edge(plane, a, c), false, "active")
					plane.Path("second edge", edge(plane, b, d), false, "active")
					record(chart, t, exchanges, tourLength(tour, distance))
				}
			}
		}
	}
	t.Note("A whole sweep found no exchange that shortens the tour: it is 2-optimal")
	plane.Path("first edge", nil, false, nil)
	plane.Path("second edge", nil, false, nil)
	plane.Path("tour", route(plane, tour), true, "done")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var tour []int // in the order given
	for _, city := range input.Get("cities").Items() {
		tour = append(tour, plane.AddPoint(city.At(0).Float(), city.At(1).Float(), name(len(tour)), "dot"))
	}
	plane.Path("tour", route(plane, tour), true, nil)
	chart := t.Plot("tour length", []string{"length"}, "exchanges", "length")
	twoOpt(plane, chart, t, tour, distances(plane, len(tour)))
}
