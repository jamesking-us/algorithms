// Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative.
package dijkstra

import (
	"math"

	"algoviz"
)

// shortestPaths returns the cost of the cheapest route from source to each node (infinity if
// none).
func shortestPaths(g *algoviz.Graph, t *algoviz.Tracer, source int) []float64 {
	dist := make([]float64, g.Size())
	parent := make([]int, g.Size())
	for i := range dist {
		dist[i] = math.Inf(1)
		parent[i] = -1
	}
	done := make([]bool, g.Size())
	frontier := t.PriorityQueue("frontier", "g")

	dist[source] = 0
	g.SetValue(source, 0)
	g.MarkNode(source, "frontier")
	frontier.Push(source, 0)

	for !frontier.Empty() {
		u := frontier.Pop()
		if done[u] {
			continue // a stale entry: u was settled earlier by a cheaper route
		}
		done[u] = true
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			candidate := dist[u] + g.Weight(u, v)
			if candidate < dist[v] {
				if parent[v] != -1 {
					g.MarkEdge(parent[v], v, "idle")
				}
				dist[v] = candidate
				parent[v] = u
				g.SetValue(v, candidate)
				g.MarkEdge(u, v, "tree")
				g.MarkNode(v, "frontier")
				frontier.Push(v, candidate)
			}
		}
		g.MarkNode(u, "done")
	}
	return dist
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shortestPaths(t.Graph("g", input.Get("graph")), t, input.Get("source").Int())
}
