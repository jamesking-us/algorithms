// Depth-first search: follow one route as far as it goes, then back up and try the next.
package depthfirstsearch

import "algoviz"

// search returns the nodes that can be reached from source, in the order they were discovered.
func search(g *algoviz.Graph, t *algoviz.Tracer, source int) []int {
	visited := make([]bool, g.Size())
	order := t.List("order", "g")
	visit(g, t, source, visited, order)
	return order.Values()
}

func visit(g *algoviz.Graph, t *algoviz.Tracer, u int, visited []bool, order *algoviz.List[int]) {
	t.Enter("visit", "node", g.Label(u))
	visited[u] = true
	order.Append(u)
	g.SetValue(u, float64(order.Len()))
	g.MarkNode(u, "active")
	for v := range g.Neighbors(u) {
		if !visited[v] {
			g.MarkEdge(u, v, "tree")
			visit(g, t, v, visited, order)
		}
	}
	g.MarkNode(u, "visited")
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Graph("g", input.Get("graph")), t, input.Get("source").Int())
}
