// Bellman-Ford: cheapest routes from one source when edge weights may be negative.
package bellmanford

import (
	"math"

	"algoviz"
)

// shortestPaths returns the cost of the cheapest route from source to each node (infinity if
// none), or nil if a negative cycle can be reached from source.
func shortestPaths(g *algoviz.Graph, t *algoviz.Tracer, source int) []float64 {
	n := g.Size()
	dist := make([]float64, n)
	parent := make([]int, n)
	for i := range dist {
		dist[i] = math.Inf(1)
		parent[i] = -1
	}

	dist[source] = 0
	g.SetValue(source, 0)
	g.MarkNode(source, "frontier")

	for number := 1; number <= n; number++ {
		t.Set("pass", number)
		improved := false
		for _, edge := range g.Edges() {
			u := edge.U
			v := edge.V
			g.Inspect(u, v)
			if dist[u]+edge.Weight < dist[v] {
				if number == n {
					// A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
					parent[v] = u
					markNegativeCycle(g, v, parent)
					t.Note("Negative cycle: every trip round it lowers the cost, so no cheapest route exists")
					return nil
				}
				if math.IsInf(dist[v], 1) {
					g.MarkNode(v, "frontier")
				}
				if parent[v] != u {
					if parent[v] != -1 {
						g.MarkEdge(parent[v], v, "idle")
					}
					g.MarkEdge(u, v, "tree")
					parent[v] = u
				}
				dist[v] = dist[u] + edge.Weight
				g.SetValue(v, dist[v])
				improved = true
			}
		}
		if !improved {
			break // a whole pass changed nothing, so no later pass can either
		}
	}

	for v := 0; v < n; v++ {
		if dist[v] < math.Inf(1) {
			g.MarkNode(v, "done")
		}
	}
	return dist
}

// markNegativeCycle walks back from v along the edges that set each cost; after n steps the walk
// is inside the cycle.
func markNegativeCycle(g *algoviz.Graph, v int, parent []int) {
	start := v
	for step := 0; step < g.Size(); step++ {
		start = parent[start]
	}
	node := start
	for {
		g.MarkNode(node, "path")
		g.MarkEdge(parent[node], node, "path")
		node = parent[node]
		if node == start {
			break
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	shortestPaths(t.Graph("g", input.Get("graph")), t, input.Get("source").Int())
}
