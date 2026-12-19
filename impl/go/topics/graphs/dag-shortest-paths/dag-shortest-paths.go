// Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order.
package dagshortestpaths

import (
	"math"

	"algoviz"
)

// topologicalOrder is Kahn's algorithm: returns the nodes in an order where every edge points forward.
func topologicalOrder(g *algoviz.Graph, t *algoviz.Tracer) []int {
	indegree := make([]int, g.Size())
	for _, e := range g.Edges() {
		indegree[e.V] += 1
	}
	ready := t.Queue("ready", "g")
	order := t.List("order", "g")
	for u := 0; u < g.Size(); u++ {
		if indegree[u] == 0 {
			ready.Push(u)
		}
	}
	for !ready.Empty() {
		u := ready.Pop()
		order.Append(u)
		g.MarkNode(u, "visited")
		for v := range g.Neighbors(u) {
			indegree[v] -= 1
			if indegree[v] == 0 {
				ready.Push(v)
			}
		}
	}
	return order.Values()
}

// shortestPaths returns the cost of the cheapest route from source to each node (infinity if none).
//
// With longest, it returns the cost of the dearest route instead (minus infinity if none). Edge
// weights may be negative; the graph must have no cycle.
func shortestPaths(g *algoviz.Graph, t *algoviz.Tracer, source int, longest bool) []float64 {
	order := topologicalOrder(g, t)
	if longest {
		t.Note("Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes")
	} else {
		t.Note("Every edge points forward in this order, so one pass relaxes each edge after its tail is final")
	}
	unreached := math.Inf(1)
	if longest {
		unreached = math.Inf(-1)
	}
	dist := make([]float64, g.Size())
	parent := make([]int, g.Size())
	for i := range dist {
		dist[i] = unreached
		parent[i] = -1
	}
	dist[source] = 0
	g.SetValue(source, 0)

	for _, u := range order {
		if dist[u] == unreached {
			g.MarkNode(u, "rejected") // no route from the source reaches u
			continue
		}
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			candidate := dist[u] + g.Weight(u, v)
			better := candidate < dist[v]
			if longest {
				better = candidate > dist[v]
			}
			if better {
				if parent[v] != -1 {
					g.MarkEdge(parent[v], v, "idle")
				}
				dist[v] = candidate
				parent[v] = u
				g.SetValue(v, candidate)
				g.MarkEdge(u, v, "tree")
			}
		}
		g.MarkNode(u, "done")
	}
	return dist
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	g := t.Graph("g", input.Get("graph"))
	shortestPaths(g, t, input.Get("source").Int(), input.Get("longest").Bool())
}
