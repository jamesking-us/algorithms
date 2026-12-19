// Bipartite check: try to split the nodes into two sides so that every edge crosses between them.
package bipartitecheck

import (
	"slices"

	"algoviz"
)

// check two-colours an undirected graph breadth-first, one connected component at a time.
//
// If the graph is bipartite, side[u] is 0 or 1 and cycle is empty. Otherwise cycle lists the
// nodes of a cycle of odd length, which proves that no split exists.
func check(g *algoviz.Graph, t *algoviz.Tracer) (side []int, cycle []int) {
	side = make([]int, g.Size())
	parent := make([]int, g.Size())
	for i := range side {
		side[i] = -1
		parent[i] = -1
	}
	queue := t.Queue("queue", "g")

	for start := 0; start < g.Size(); start++ {
		if side[start] != -1 {
			continue // already coloured as part of an earlier component
		}
		side[start] = 0
		g.SetValue(start, 0)
		g.MarkNode(start, "frontier")
		queue.Push(start)
		for !queue.Empty() {
			u := queue.Pop()
			g.MarkNode(u, "active")
			for v := range g.Neighbors(u) {
				switch side[v] {
				case -1:
					side[v] = 1 - side[u] // a neighbour must go on the other side
					parent[v] = u
					g.SetValue(v, float64(side[v]))
					g.MarkEdge(u, v, "tree")
					g.MarkNode(v, "frontier")
					queue.Push(v)
				case side[u]:
					cycle := oddCycle(g, parent, u, v)
					t.Note(g.Label(u) + " and " + g.Label(v) + " are joined but on the same side: not bipartite")
					return side, cycle
				}
			}
			g.MarkNode(u, "visited")
		}
	}

	t.Note("Every edge joins side 0 to side 1: the graph is bipartite")
	return side, nil
}

// oddCycle climbs from two nodes on the same side, which are at the same depth, until the climbs
// meet.
func oddCycle(g *algoviz.Graph, parent []int, u, v int) []int {
	upFromU := []int{u}
	upFromV := []int{v}
	g.MarkEdge(u, v, "path")
	for u != v {
		g.MarkEdge(u, parent[u], "path")
		g.MarkEdge(v, parent[v], "path")
		u = parent[u]
		v = parent[v]
		upFromU = append(upFromU, u)
		upFromV = append(upFromV, v)
	}
	upFromV = upFromV[:len(upFromV)-1] // the meeting point is already at the end of the other climb
	slices.Reverse(upFromV)
	return append(upFromU, upFromV...)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	check(t.Graph("g", input.Get("graph")), t)
}
