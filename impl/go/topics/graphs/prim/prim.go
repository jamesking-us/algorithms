// Prim's algorithm: grow a minimum spanning tree outwards from one node.
package prim

import (
	"math"

	"algoviz"
)

// spanningTree returns each node's parent in a minimum spanning tree of start's component. The
// tree's edges are (parent[v], v). The start node and unreachable nodes have parent -1.
func spanningTree(g *algoviz.Graph, t *algoviz.Tracer, start int) []int {
	cost := make([]float64, g.Size()) // the cheapest known edge joining each node to the tree
	parent := make([]int, g.Size())
	for i := range cost {
		cost[i] = math.Inf(1)
		parent[i] = -1
	}
	inTree := make([]bool, g.Size())
	frontier := t.PriorityQueue("frontier", "g")
	total := 0.0

	cost[start] = 0
	g.SetValue(start, 0)
	g.MarkNode(start, "frontier")
	frontier.Push(start, 0)

	for !frontier.Empty() {
		u := frontier.Pop()
		if inTree[u] {
			continue // a stale entry: u joined the tree earlier by a cheaper edge
		}
		inTree[u] = true
		g.MarkNode(u, "active")
		if parent[u] != -1 {
			g.MarkEdge(parent[u], u, "tree")
			total += cost[u]
			t.Set("total weight", total)
		}
		for v := range g.Neighbors(u) {
			weight := g.Weight(u, v)
			if !inTree[v] && weight < cost[v] {
				cost[v] = weight
				parent[v] = u
				g.SetValue(v, weight)
				g.MarkNode(v, "frontier")
				frontier.Push(v, weight)
			}
		}
		g.MarkNode(u, "done")
	}
	return parent
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	spanningTree(t.Graph("g", input.Get("graph")), t, input.Get("start").Int())
}
