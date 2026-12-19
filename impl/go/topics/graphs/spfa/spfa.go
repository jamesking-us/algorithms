// Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost
// just went down.
package spfa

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
	edgesOnRoute := make([]int, n) // how many edges the route that set each cost has
	var labels []string
	for u := 0; u < n; u++ {
		labels = append(labels, g.Label(u))
	}
	hops := t.Table("hops", []string{"edges"}, labels)
	queue := t.Queue("queue", "g")
	waiting := make([]bool, n) // whether the node is in the queue

	dist[source] = 0
	g.SetValue(source, 0)
	hops.Set(0, source, 0)
	g.MarkNode(source, "frontier")
	queue.Push(source)
	waiting[source] = true
	relaxations := 0

	for !queue.Empty() {
		u := queue.Pop()
		waiting[u] = false
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			weight := g.Weight(u, v)
			if dist[u]+weight < dist[v] {
				if parent[v] != u {
					if parent[v] != -1 {
						g.MarkEdge(parent[v], v, "idle")
					}
					g.MarkEdge(u, v, "tree")
					parent[v] = u
				}
				dist[v] = dist[u] + weight
				g.SetValue(v, dist[v])
				edgesOnRoute[v] = edgesOnRoute[u] + 1
				hops.Set(0, v, edgesOnRoute[v])
				relaxations++
				t.Set("relaxations", relaxations)
				if edgesOnRoute[v] >= n {
					// A route with n edges visits some node twice, and going round that cycle made it cheaper.
					markNegativeCycle(g, v, parent)
					t.Note("Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop")
					return nil
				}
				if !waiting[v] {
					queue.Push(v)
					waiting[v] = true
					g.MarkNode(v, "frontier")
				}
			}
		}
		g.MarkNode(u, "visited")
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
