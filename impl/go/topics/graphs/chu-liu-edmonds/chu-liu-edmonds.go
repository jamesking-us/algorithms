// Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles.
package chuliuedmonds

import (
	"slices"
	"strings"

	"algoviz"
)

// levelEdge is an edge of a contracted graph: one of the original edges, k, with its ends as
// numbered in that graph.
type levelEdge struct {
	u, v, w, k int
}

// arborescence is a directed weighted graph, the root, and what the contractions have done to it
// so far. An edge of a contracted graph is still one of the original edges, with its ends renamed:
// a node made by contracting a cycle gets a new number from n upwards.
type arborescence struct {
	g            *algoviz.Graph
	t            *algoviz.Tracer
	root         int
	tail         []int
	head         []int
	original     []int
	state        []string // how each edge is marked
	members      [][]int  // the original nodes inside each node, contracted ones included
	taken        []int    // how much has been taken off every edge into each original node
	contractions int
}

func newArborescence(g *algoviz.Graph, t *algoviz.Tracer, root int) *arborescence {
	a := &arborescence{g: g, t: t, root: root}
	edges := g.Edges()
	a.tail = make([]int, len(edges))
	a.head = make([]int, len(edges))
	a.original = make([]int, len(edges))
	a.state = make([]string, len(edges))
	for k := range edges {
		a.tail[k] = edges[k].U
		a.head[k] = edges[k].V
		a.original[k] = int(edges[k].Weight)
		a.state[k] = "idle"
	}
	for u := 0; u < g.Size(); u++ {
		a.members = append(a.members, []int{u})
	}
	a.taken = make([]int, g.Size())
	return a
}

func (a *arborescence) paint(k int, to string) {
	if a.state[k] != to {
		a.state[k] = to
		a.g.MarkEdge(a.tail[k], a.head[k], to)
	}
}

func (a *arborescence) names(group []int) string {
	sorted := slices.Clone(group)
	slices.Sort(sorted)
	var text strings.Builder
	text.WriteString(a.g.Label(sorted[0]))
	for i := 1; i < len(sorted); i++ {
		if i+1 == len(sorted) {
			text.WriteString(" and ")
		} else {
			text.WriteString(", ")
		}
		text.WriteString(a.g.Label(sorted[i]))
	}
	return text.String()
}

func (a *arborescence) arrow(k int) string {
	return a.g.Label(a.tail[k]) + " → " + a.g.Label(a.head[k])
}

// solve returns the original edges of a cheapest arborescence of this graph, or false if some
// node cannot be reached.
func (a *arborescence) solve(nodes []int, edges []levelEdge, depth int) ([]int, bool) {
	g, t, root := a.g, a.t, a.root
	t.Enter("solve", "depth", depth, "nodes", len(nodes))
	// Every node but the root takes its cheapest incoming edge (the first, if several tie).
	cheapest := make([]int, len(a.members)) // an index into edges
	for i := range cheapest {
		cheapest[i] = -1
	}
	for i, e := range edges {
		if e.v != root {
			g.Inspect(a.tail[e.k], a.head[e.k])
			if cheapest[e.v] == -1 || e.w < edges[cheapest[e.v]].w {
				cheapest[e.v] = i
			}
		}
	}
	for _, v := range nodes {
		if v == root {
			continue
		}
		if cheapest[v] == -1 {
			t.Note("No edge leads into " + a.names(a.members[v]) + " from anywhere else, so the root cannot reach it")
			for _, x := range a.members[v] {
				g.MarkNode(x, "rejected")
			}
			t.Exit()
			return nil, false
		}
		a.paint(edges[cheapest[v]].k, "frontier")
	}

	parent := make([]int, len(a.members))
	for i := range parent {
		parent[i] = -1
	}
	for _, v := range nodes {
		if v != root {
			parent[v] = edges[cheapest[v]].u
		}
	}
	cycle := a.findCycle(nodes, parent)
	if len(cycle) == 0 {
		t.Exit()
		chosen := []int{}
		for _, v := range nodes {
			if v != root {
				chosen = append(chosen, edges[cheapest[v]].k)
			}
		}
		return chosen, true
	}

	// Contract the cycle into one new node. An edge entering the cycle at v now costs what it
	// would add to the cycle: its weight less the weight of v's own choice, which it replaces.
	inside := make([]bool, len(a.members)+1)
	var group []int
	for _, v := range cycle {
		inside[v] = true
		group = append(group, a.members[v]...)
	}
	t.Note("The cheapest edges into " + a.names(group) + " form a cycle: contract it into one node")
	for _, v := range cycle {
		a.paint(edges[cheapest[v]].k, "active")
	}
	merged := len(a.members)
	a.members = append(a.members, group)
	a.contractions++
	var contracted []levelEdge
	for _, e := range edges {
		if inside[e.u] && inside[e.v] {
			if a.state[e.k] != "active" {
				a.paint(e.k, "rejected") // inside the cycle: it can never be needed
			}
		} else if inside[e.v] {
			reduced := e.w - edges[cheapest[e.v]].w
			if reduced != e.w {
				g.SetWeight(a.tail[e.k], a.head[e.k], float64(reduced))
			}
			contracted = append(contracted, levelEdge{e.u, merged, reduced, e.k})
		} else if inside[e.u] {
			contracted = append(contracted, levelEdge{merged, e.v, e.w, e.k})
		} else {
			contracted = append(contracted, e)
		}
	}
	for _, v := range cycle {
		for _, x := range a.members[v] {
			a.taken[x] += edges[cheapest[v]].w
			g.SetValue(x, float64(a.taken[x]))
		}
	}
	var rest []int
	for _, v := range nodes {
		if !inside[v] {
			rest = append(rest, v)
		}
	}
	rest = append(rest, merged)

	chosen, ok := a.solve(rest, contracted, depth+1)
	if !ok {
		t.Exit()
		return nil, false
	}
	// Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
	// replaces that node's own choice; every other edge of the cycle stays.
	headHere := make([]int, len(a.original))
	for _, e := range edges {
		headHere[e.k] = e.v
	}
	entry := -1
	for _, k := range chosen {
		if inside[headHere[k]] {
			entry = k
		}
	}
	dropped := edges[cheapest[headHere[entry]]].k
	t.Note("Expand " + a.names(group) + ": " + a.arrow(entry) + " enters it, so " +
		a.arrow(dropped) + " leaves the cycle")
	a.paint(dropped, "rejected")
	t.Exit()
	for _, v := range cycle {
		if edges[cheapest[v]].k != dropped {
			chosen = append(chosen, edges[cheapest[v]].k)
		}
	}
	return chosen, true
}

// findCycle follows each node's chosen edge backwards. Returns the nodes of the first cycle met,
// in edge order, or none.
func (a *arborescence) findCycle(nodes []int, parent []int) []int {
	walk := make([]int, len(a.members)) // which walk first reached each node
	for i := range walk {
		walk[i] = -1
	}
	for number := 0; number < len(nodes); number++ {
		v := nodes[number]
		for v != a.root && walk[v] == -1 {
			walk[v] = number
			v = parent[v]
		}
		if v != a.root && walk[v] == number {
			cycle := []int{v}
			for u := parent[v]; u != v; u = parent[u] {
				cycle = append(cycle, u)
			}
			slices.Reverse(cycle)
			return cycle
		}
	}
	return nil
}

// minArborescence returns the edges (indices in input order) of a cheapest arborescence rooted at
// the root, or false if some node cannot be reached.
func (a *arborescence) minArborescence() ([]int, bool) {
	g, t := a.g, a.t
	g.MarkNode(a.root, "pivot")
	var edges []levelEdge
	for k := range a.original {
		edges = append(edges, levelEdge{a.tail[k], a.head[k], a.original[k], k})
	}
	var nodes []int
	for u := 0; u < g.Size(); u++ {
		nodes = append(nodes, u)
	}
	chosen, ok := a.solve(nodes, edges, 0)
	if !ok {
		return nil, false
	}

	// Show the answer on the original weights.
	for u := 0; u < g.Size(); u++ {
		if a.taken[u] > 0 {
			g.ClearValue(u)
		}
	}
	for k := range a.original {
		if int(g.Weight(a.tail[k], a.head[k])) != a.original[k] {
			g.SetWeight(a.tail[k], a.head[k], float64(a.original[k]))
		}
	}
	inAnswer := make([]bool, len(a.original))
	total := 0
	for _, k := range chosen {
		inAnswer[k] = true
		total += a.original[k]
	}
	for k := range a.original {
		if inAnswer[k] {
			a.paint(k, "tree")
		} else if a.state[k] != "rejected" {
			a.paint(k, "idle")
		}
	}
	t.Set("total weight", total)
	slices.Sort(chosen)
	return chosen, true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	newArborescence(t.Graph("g", input.Get("graph")), t, input.Get("root").Int()).minArborescence()
}
