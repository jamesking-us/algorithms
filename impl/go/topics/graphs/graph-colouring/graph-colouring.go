// Graph colouring: give each node the smallest colour no neighbour has, and see how much the order
// matters.
package graphcolouring

import (
	"cmp"
	"slices"

	"algoviz"
)

// greedyColouring colours the nodes one at a time in the given order. Colours are numbered from
// 1. It returns the colour of each node. name labels the order on screen.
func greedyColouring(g *algoviz.Graph, t *algoviz.Tracer, order []int, name string) []int {
	colour := make([]int, g.Size()) // 0: not coloured yet
	used := 0
	// takenBy[c] == u means a neighbour of u has colour c. One array serves every node without
	// being cleared.
	takenBy := make([]int, g.Size()+2)
	for i := range takenBy {
		takenBy[i] = -1
	}
	coloured := t.List(name, "g")
	for _, u := range order {
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			takenBy[colour[v]] = u
		}
		c := 1
		for takenBy[c] == u {
			c++
		}
		colour[u] = c
		g.SetValue(u, float64(c))
		g.MarkNode(u, "done")
		coloured.Append(u)
		if c > used {
			used = c
			t.Set("colours, "+name, used)
		}
	}
	return colour
}

// largestDegreeFirst returns the nodes sorted by how many neighbours they have, most first. Ties
// keep their numbering.
func largestDegreeFirst(g *algoviz.Graph) []int {
	degree := make([]int, g.Size())
	for _, edge := range g.Edges() {
		degree[edge.U]++
		degree[edge.V]++
	}
	order := make([]int, g.Size())
	for u := range order {
		order[u] = u
	}
	slices.SortStableFunc(order, func(a, b int) int { return cmp.Compare(degree[b], degree[a]) })
	return order
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	g := t.Graph("g", input.Get("graph"))
	greedyColouring(g, t, input.Get("order").Ints(), "given order")

	t.Note("The same graph again, this time colouring the nodes with the most neighbours first")
	for u := 0; u < g.Size(); u++ {
		g.ClearValue(u)
		g.MarkNode(u, "idle")
	}
	greedyColouring(g, t, largestDegreeFirst(g), "degree order")
}
