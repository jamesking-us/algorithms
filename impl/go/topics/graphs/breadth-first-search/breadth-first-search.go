// Breadth-first search: visit nodes in order of their distance from the source.
package breadthfirstsearch

import "algoviz"

// breadthFirstSearch returns the number of edges on a shortest path from source to each node
// (-1 if none).
func breadthFirstSearch(g *algoviz.Graph, t *algoviz.Tracer, source int) []int {
	dist := make([]int, g.Size())
	for i := range dist {
		dist[i] = -1
	}
	queue := t.Queue("queue", "g")

	dist[source] = 0
	g.SetValue(source, 0)
	g.MarkNode(source, "frontier")
	queue.Push(source)

	for !queue.Empty() {
		u := queue.Pop()
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			if dist[v] == -1 {
				dist[v] = dist[u] + 1
				g.SetValue(v, float64(dist[v]))
				g.MarkEdge(u, v, "tree")
				g.MarkNode(v, "frontier")
				queue.Push(v)
			}
		}
		g.MarkNode(u, "visited")
	}
	return dist
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	breadthFirstSearch(t.Graph("g", input.Get("graph")), t, input.Get("source").Int())
}
