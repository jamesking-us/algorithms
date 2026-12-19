// Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle.
package kruskal

import (
	"cmp"
	"slices"

	"algoviz"
)

// spanningForest returns the edges of a minimum spanning forest, in the order they were chosen.
func spanningForest(g *algoviz.Graph, t *algoviz.Tracer) []algoviz.Edge {
	edges := g.Edges()
	byWeight := make([]int, len(edges))
	for k := range edges {
		byWeight[k] = k
	}
	slices.SortStableFunc(byWeight, func(a, b int) int { // ties keep input order
		return cmp.Compare(edges[a].Weight, edges[b].Weight)
	})
	leader := make([]int, g.Size()) // union-find: follow leader[] upwards to reach a tree's root
	size := make([]int, g.Size())
	for x := 0; x < g.Size(); x++ {
		leader[x] = x
		size[x] = 1
	}
	var chosen []algoviz.Edge
	total := 0.0

	for _, k := range byWeight {
		edge := edges[k]
		u := edge.U
		v := edge.V
		g.Inspect(u, v)
		rootU := find(leader, u)
		rootV := find(leader, v)
		if rootU == rootV {
			g.MarkEdge(u, v, "rejected") // u and v are already joined: this edge would close a cycle
			continue
		}
		union(leader, size, rootU, rootV)
		chosen = append(chosen, edge)
		g.MarkEdge(u, v, "tree")
		total += edge.Weight
		t.Set("total weight", total)
	}
	return chosen
}

// find returns the root of x's tree, pointing everything on the way straight at it.
func find(leader []int, x int) int {
	if leader[x] != x {
		leader[x] = find(leader, leader[x])
	}
	return leader[x]
}

// union joins the trees rooted at a and b, hanging the smaller under the larger.
func union(leader, size []int, a, b int) {
	if size[a] < size[b] {
		a, b = b, a
	}
	leader[b] = a
	size[a] += size[b]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	spanningForest(t.Graph("g", input.Get("graph")), t)
}
