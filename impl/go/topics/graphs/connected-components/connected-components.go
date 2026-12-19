// Connected components: split an undirected graph into its separate pieces.
package connectedcomponents

import "algoviz"

// label returns the component number of each node. Components are numbered from 1 as they are
// found.
func label(g *algoviz.Graph, t *algoviz.Tracer) []int {
	component := make([]int, g.Size()) // 0 means not reached yet
	count := 0
	queue := t.Queue("queue", "g")

	for start := 0; start < g.Size(); start++ {
		if component[start] != 0 {
			continue // already part of an earlier component
		}
		count++
		t.Set("components", count)
		component[start] = count
		g.SetValue(start, float64(count))
		g.MarkNode(start, "frontier")
		queue.Push(start)

		for !queue.Empty() {
			u := queue.Pop()
			g.MarkNode(u, "active")
			for v := range g.Neighbors(u) {
				if component[v] == 0 {
					component[v] = count
					g.SetValue(v, float64(count))
					g.MarkEdge(u, v, "tree")
					g.MarkNode(v, "frontier")
					queue.Push(v)
				}
			}
			g.MarkNode(u, "visited")
		}
	}
	return component
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	label(t.Graph("g", input.Get("graph")), t)
}
