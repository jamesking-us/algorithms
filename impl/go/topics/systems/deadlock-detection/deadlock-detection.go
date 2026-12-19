// Deadlock detection: when every resource has a single instance, the processes are deadlocked
// exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
// then search it depth first for a cycle.
package deadlockdetection

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

type state int

const (
	unseen state = iota
	onPath
	finished
)

// waitFor is a wait-for edge: process p waits for process q, because q holds resource via.
type waitFor struct {
	p, q, via int
}

// waitForEdges returns the wait-for edges, each with the resource it goes through. In the
// resource-allocation graph an edge P -> R is a request and R -> Q an assignment. P waits for Q
// when it requests a resource that Q holds.
func waitForEdges(rag *algoviz.Graph, processes int) []waitFor {
	var edges []waitFor
	for p := 0; p < processes; p++ {
		for r := range rag.Neighbors(p) { // p requests r
			for q := range rag.Neighbors(r) { // r is held by q
				if find(edges, p, q) < 0 {
					edges = append(edges, waitFor{p, q, r})
				}
			}
		}
	}
	return edges
}

// find returns the position of the edge p -> q, or -1.
func find(edges []waitFor, p, q int) int {
	for k := range edges {
		if edges[k].p == p && edges[k].q == q {
			return k
		}
	}
	return -1
}

// findDeadlock returns the processes on one cycle of the wait-for graph, in the order they wait
// for one another, or an empty slice if there is no cycle.
func findDeadlock(g *algoviz.Graph, t *algoviz.Tracer) []int {
	st := make([]state, g.Size())
	parent := make([]int, g.Size())
	for k := range parent {
		parent[k] = -1
	}
	cycle := t.List("deadlocked", "wait-for")
	for start := 0; start < g.Size(); start++ {
		if st[start] == unseen && visit(g, t, start, st, parent, cycle) {
			break
		}
	}
	return cycle.Values()
}

// visit follows everything u waits for. It returns true as soon as a cycle has been found.
func visit(g *algoviz.Graph, t *algoviz.Tracer, u int, st []state, parent []int, cycle *algoviz.List[int]) bool {
	t.Enter("visit", "process", g.Label(u))
	st[u] = onPath
	g.MarkNode(u, "active")
	found := false
	for v := range g.Neighbors(u) {
		switch st[v] {
		case onPath:
			recordCycle(g, u, v, parent, cycle) // v waits, through the path, for u, and u waits for v
			found = true
		case unseen:
			parent[v] = u
			g.MarkEdge(u, v, "tree")
			found = visit(g, t, v, st, parent, cycle)
		default:
			g.MarkEdge(u, v, "rejected") // v is finished: nothing it waits for leads back here
		}
		if found {
			break
		}
	}
	if !found {
		st[u] = finished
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

// graphSpec returns the wait-for graph in the standard input shape, which is what the tracer
// builds graphs from. It is written out as JSON text and parsed; labels must not contain quotes or
// backslashes.
func graphSpec(nodes []algoviz.JSON, edges []waitFor) algoviz.JSON {
	var text strings.Builder
	text.WriteString(`{"directed": true, "nodes": [`)
	for k, node := range nodes {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString(`{"label": "` + node.Get("label").Str() + `"`)
		if node.Has("x") && node.Has("y") {
			text.WriteString(`, "x": ` + strconv.FormatFloat(node.Get("x").Float(), 'g', -1, 64))
			text.WriteString(`, "y": ` + strconv.FormatFloat(node.Get("y").Float(), 'g', -1, 64))
		}
		text.WriteString("}")
	}
	text.WriteString(`], "edges": [`)
	for k, e := range edges {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString("[" + strconv.Itoa(e.p) + ", " + strconv.Itoa(e.q) + "]")
	}
	text.WriteString("]}")
	return algoviz.MustParseJSON(text.String())
}

// detect detects a deadlock among the first processes nodes of the resource-allocation graph.
func detect(graph algoviz.JSON, processes int, t *algoviz.Tracer) []int {
	rag := t.Graph("resources", graph)
	edges := waitForEdges(rag, processes)
	wf := t.Graph("wait-for", graphSpec(graph.Get("nodes").Items()[:processes], edges))
	cycle := findDeadlock(wf, t)
	if len(cycle) == 0 {
		t.Note("Every process finished without waiting, through others, for itself: no deadlock")
		return cycle
	}
	var names []string
	for _, p := range cycle {
		names = append(names, wf.Label(p))
	}
	t.Note(strings.Join(names, ", ") + " wait for one another in a circle: they are deadlocked")
	for k := range cycle {
		p := cycle[k]
		q := cycle[(k+1)%len(cycle)]
		r := edges[find(edges, p, q)].via
		rag.MarkNode(p, "path")
		rag.MarkNode(r, "path")
		rag.MarkEdge(p, r, "path")
		rag.MarkEdge(r, q, "path")
	}
	return cycle
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Deadlocked")
	detect(input.Get("graph"), input.Get("processes").Int(), t)
}
