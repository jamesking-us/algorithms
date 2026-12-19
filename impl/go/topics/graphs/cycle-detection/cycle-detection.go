// Cycle detection in a directed graph: depth-first search that watches its own path.
package cycledetection

import (
	"slices"

	"algoviz"
)

type state int

const (
	unseen state = iota
	onPath
	finished
)

// findCycle returns the nodes of one cycle, in the order the edges run, or an empty list if there
// is none.
func findCycle(g *algoviz.Graph, t *algoviz.Tracer) []int {
	states := make([]state, g.Size())
	parent := make([]int, g.Size())
	for i := range parent {
		parent[i] = -1
	}
	cycle := t.List("cycle", "g")

	for start := 0; start < g.Size(); start++ {
		if states[start] == unseen && visit(g, t, start, states, parent, cycle) {
			break
		}
	}
	if cycle.Empty() {
		t.Note("Every node finished without an edge back to the current path: no cycle")
	}
	return cycle.Values()
}

// visit explores everything reachable from u. It returns true as soon as a cycle has been found.
func visit(g *algoviz.Graph, t *algoviz.Tracer, u int, states []state, parent []int, cycle *algoviz.List[int]) bool {
	t.Enter("visit", "node", g.Label(u))
	states[u] = onPath
	g.MarkNode(u, "active")
	found := false
	for v := range g.Neighbors(u) {
		switch states[v] {
		case onPath:
			recordCycle(g, u, v, parent, cycle) // v leads to u, and u -> v closes the loop
			found = true
		case unseen:
			parent[v] = u
			g.MarkEdge(u, v, "tree")
			found = visit(g, t, v, states, parent, cycle)
		default:
			g.MarkEdge(u, v, "rejected") // v is finished: nothing beyond it leads back here
		}
		if found {
			break
		}
	}
	if !found {
		states[u] = finished
		g.MarkNode(u, "visited")
	}
	t.Exit()
	return found
}

// recordCycle records the cycle: the path from v down to u, followed by the edge u -> v.
func recordCycle(g *algoviz.Graph, u, v int, parent []int, cycle *algoviz.List[int]) {
	nodes := []int{u}
	for nodes[len(nodes)-1] != v {
		nodes = append(nodes, parent[nodes[len(nodes)-1]])
	}
	slices.Reverse(nodes)
	for k := range nodes {
		cycle.Append(nodes[k])
		g.MarkNode(nodes[k], "path")
		g.MarkEdge(nodes[k], nodes[(k+1)%len(nodes)], "path")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	findCycle(t.Graph("g", input.Get("graph")), t)
}
