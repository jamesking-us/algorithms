// Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities.
package heldkarptsp

import (
	"strings"

	"algoviz"
)

// countCities tells how many cities are in a subset. Bit k of a subset is set when city k is in it.
func countCities(subset int) int {
	count := 0
	for subset > 0 {
		count += subset & 1
		subset >>= 1
	}
	return count
}

// road is the length of the road from city u to city v.
func road(g *algoviz.Graph, u, v int) int {
	return int(g.Weight(u, v))
}

// setLabel is a short name for a set of cities: their labels run together.
//
// A set of more than three cities is named by the cities it leaves out, after a minus
// sign, or is called "all" if it leaves out none: longer names would not fit over a column.
func setLabel(g *algoviz.Graph, subset int) string {
	var inside, outside strings.Builder
	for city := 1; city < g.Size(); city++ {
		if subset&(1<<city) != 0 {
			inside.WriteString(g.Label(city))
		} else {
			outside.WriteString(g.Label(city))
		}
	}
	if countCities(subset) <= 3 {
		return inside.String()
	}
	if outside.Len() > 0 {
		return "-" + outside.String()
	}
	return "all"
}

// heldKarp returns the length of a shortest tour that starts and ends at city 0, and the tour itself.
//
// Every pair of cities must be joined by a road, and there must be at least two cities.
func heldKarp(g *algoviz.Graph, t *algoviz.Tracer) (int, []int) {
	n := g.Size()
	// Every non-empty set of cities that leaves out the start, smallest sets first.
	var subsets []int
	columnOf := make([]int, 1<<n)
	for size := 1; size < n; size++ {
		for subset := 2; subset < 1<<n; subset += 2 {
			if countCities(subset) == size {
				columnOf[subset] = len(subsets)
				subsets = append(subsets, subset)
			}
		}
	}

	// The cell for city j and set S holds the length of the shortest path that starts at
	// city 0, visits every city of S and no other, and ends at j, which is in S.
	// City j has row j - 1; the sets are the columns.
	var rowLabels []string
	for city := 1; city < n; city++ {
		rowLabels = append(rowLabels, g.Label(city))
	}
	var colLabels []string
	for _, subset := range subsets {
		colLabels = append(colLabels, setLabel(g, subset))
	}
	cost := t.Table("cost", rowLabels, colLabels)

	quiet := false // with six cities or more, the candidates for the larger sets are not shown
	for _, subset := range subsets {
		if n > 5 && countCities(subset) == 3 && !quiet {
			quiet = true
			t.Note("Larger sets are filled in the same way. From here on only the result in each cell is shown")
		}
		for last := 1; last < n; last++ {
			if subset&(1<<last) == 0 {
				continue
			}
			rest := subset ^ (1 << last) // the cities visited before the last one
			if rest == 0 {
				g.Inspect(0, last)
				cost.Set(last-1, columnOf[subset], road(g, 0, last)) // straight from the start
				continue
			}
			if quiet {
				t.Pause()
			}
			shortest := -1
			for before := 1; before < n; before++ {
				if rest&(1<<before) != 0 {
					soFar := cost.Get(before-1, columnOf[rest])
					g.Inspect(before, last)
					candidate := soFar + road(g, before, last)
					if shortest < 0 || candidate < shortest {
						shortest = candidate
					}
				}
			}
			t.Resume()
			cost.Set(last-1, columnOf[subset], shortest)
		}
	}

	// Close the tour: from the last city of a path through all of them, go back to the start.
	everything := subsets[len(subsets)-1]
	bestLength := -1
	bestLast := 0
	for last := 1; last < n; last++ {
		soFar := cost.Get(last-1, columnOf[everything])
		g.Inspect(last, 0)
		candidate := soFar + road(g, last, 0)
		if bestLength < 0 || candidate < bestLength {
			bestLength = candidate
			bestLast = last
		}
	}
	t.Set("tour length", bestLength)

	// Walk back through the table. Each cell on the way was built from one cell of the set
	// without its last city: the first one that gives exactly the cell's value.
	tour := make([]int, n+1)
	g.MarkEdge(bestLast, 0, "path")
	subset := everything
	last := bestLast
	for position := n - 1; position > 0; position-- {
		tour[position] = last
		cost.Mark(last-1, columnOf[subset], "path")
		rest := subset ^ (1 << last)
		previous := 0 // the start, unless a city of the rest leads here
		for before := 1; before < n; before++ {
			if rest&(1<<before) != 0 {
				through := cost.Value(before-1, columnOf[rest]) + road(g, before, last)
				if through == cost.Value(last-1, columnOf[subset]) {
					previous = before
					break
				}
			}
		}
		g.MarkEdge(previous, last, "path")
		subset = rest
		last = previous
	}

	order := t.List("tour", "cities")
	for _, city := range tour {
		order.Append(city)
	}
	return bestLength, tour
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	heldKarp(t.Graph("cities", input.Get("graph")), t)
}
