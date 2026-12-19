// Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt.
package nearestneighbourtsp

import (
	"slices"
	"strconv"

	"algoviz"
)

// tourLength is the length of the closed tour, including the leg from the last city back to the first.
func tourLength(g *algoviz.Graph, tour []int) int {
	total := 0
	for i := range tour {
		total += int(g.Weight(tour[i], tour[(i+1)%len(tour)]))
	}
	return total
}

// nearestNeighbour builds a tour from start by always moving to the nearest unvisited city. Ties
// go to the earlier edge.
func nearestNeighbour(g *algoviz.Graph, t *algoviz.Tracer, start int) []int {
	visited := make([]bool, g.Size())
	tour := []int{start}
	visited[start] = true
	g.MarkNode(start, "active")
	g.SetValue(start, 1)
	current := start
	length := 0
	for len(tour) < g.Size() {
		nearest := -1
		for v := range g.Neighbors(current) {
			if !visited[v] && (nearest == -1 || g.Weight(current, v) < g.Weight(current, nearest)) {
				nearest = v
			}
		}
		g.MarkNode(current, "done")
		g.MarkEdge(current, nearest, "path")
		visited[nearest] = true
		tour = append(tour, nearest)
		g.SetValue(nearest, float64(len(tour)))
		g.MarkNode(nearest, "active")
		length += int(g.Weight(current, nearest))
		t.Set("tour length", length)
		current = nearest
	}
	g.MarkNode(current, "done")
	g.MarkEdge(current, start, "path") // every city is visited: go home
	length += int(g.Weight(current, start))
	t.Set("tour length", length)
	return tour
}

// twoOpt exchanges two legs of the tour for two shorter ones, again and again, until no exchange helps.
func twoOpt(g *algoviz.Graph, t *algoviz.Tracer, tour []int) {
	n := len(tour)
	length := tourLength(g, tour)
	improved := true
	for improved {
		improved = false
		for i := 0; i < n-2; i++ {
			for j := i + 2; j < n; j++ {
				if i == 0 && j == n-1 {
					continue // these two legs meet at the first city: there is nothing to exchange
				}
				a, b := tour[i], tour[i+1]
				c, d := tour[j], tour[(j+1)%n]
				g.MarkEdge(a, b, "active")
				g.MarkEdge(c, d, "active")
				// Replace the legs a-b and c-d by a-c and b-d: is that shorter?
				g.Inspect(a, c)
				g.Inspect(b, d)
				change := int(g.Weight(a, c) + g.Weight(b, d) - g.Weight(a, b) - g.Weight(c, d))
				if change < 0 {
					g.MarkEdge(a, b, "idle")
					g.MarkEdge(c, d, "idle")
					g.MarkEdge(a, c, "path")
					g.MarkEdge(b, d, "path")
					slices.Reverse(tour[i+1 : j+1]) // the cities from b to c, in reverse
					for k := i + 1; k <= j; k++ {
						g.SetValue(tour[k], float64(k+1))
					}
					length += change
					t.Set("tour length", length)
					improved = true
				} else {
					g.MarkEdge(a, b, "path")
					g.MarkEdge(c, d, "path")
				}
			}
		}
	}
}

// planTour returns a tour through every city, starting and ending at start.
func planTour(g *algoviz.Graph, t *algoviz.Tracer, start int) []int {
	tour := nearestNeighbour(g, t, start)
	greedy := tourLength(g, tour)
	t.Set("nearest-neighbour length", greedy)
	t.Note("The nearest-neighbour tour is " + strconv.Itoa(greedy) + " long. Now try every exchange of two legs")
	twoOpt(g, t, tour)
	shorter := greedy - tourLength(g, tour)
	if shorter > 0 {
		t.Note("No exchange helps any more: 2-opt made the tour " + strconv.Itoa(shorter) + " shorter")
	} else {
		t.Note("No exchange helps: the nearest-neighbour tour was already 2-optimal")
	}
	return tour
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	g := t.Graph("map", input.Get("graph"))
	planTour(g, t, input.Get("start").Int())
}
