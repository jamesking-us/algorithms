// Topological sort (Kahn's algorithm): order the nodes so that every edge points forward.
package topologicalsort

import "algoviz"

// sort returns every node in an order that respects the edges, or fewer nodes if there is a
// cycle.
func sort(g *algoviz.Graph, t *algoviz.Tracer) []int {
	indegree := make([]int, g.Size())
	for _, edge := range g.Edges() {
		indegree[edge.V]++
	}
	ready := t.Queue("ready", "g")
	order := t.List("order", "g")

	for u := 0; u < g.Size(); u++ {
		g.SetValue(u, float64(indegree[u]))
		if indegree[u] == 0 {
			g.MarkNode(u, "frontier")
			ready.Push(u)
		}
	}

	for !ready.Empty() {
		u := ready.Pop()
		g.MarkNode(u, "active")
		order.Append(u)
		for v := range g.Neighbors(u) {
			indegree[v]--
			g.SetValue(v, float64(indegree[v]))
			if indegree[v] == 0 {
				g.MarkNode(v, "frontier")
				ready.Push(v)
			}
		}
		g.MarkNode(u, "done")
	}

	if order.Len() < g.Size() {
		for u := 0; u < g.Size(); u++ {
			if indegree[u] > 0 {
				g.MarkNode(u, "rejected")
			}
		}
		t.Note("The nodes that are left wait on each other in a cycle: no order exists")
	}
	return order.Values()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Graph("g", input.Get("graph")), t)
}
