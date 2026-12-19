// 2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected
// components of the implication graph.
package twosat

import (
	"strconv"
	"strings"

	"algoviz"
)

// node returns the node of a literal: literal +i (variable i is true) is node 2(i - 1); literal -i
// (it is false) is the node after it.
func node(literal int) int {
	if literal < 0 {
		return 2*(-literal-1) + 1
	}
	return 2 * (literal - 1)
}

// implications returns the edges of the implication graph: a clause (a or b) means "not a implies
// b" and "not b implies a".
func implications(clauses algoviz.JSON) [][2]int {
	var edges [][2]int
	for _, clause := range clauses.Items() {
		a := clause.At(0).Int()
		b := clause.At(1).Int()
		edges = append(edges, [2]int{node(-a), node(b)})
		if a != b {
			edges = append(edges, [2]int{node(-b), node(a)})
		}
	}
	return edges
}

// satisfy returns a value for each variable that makes every clause true, or nil if there is
// none. Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
func satisfy(g *algoviz.Graph, t *algoviz.Tracer) []bool {
	component := stronglyConnectedComponents(g, t)
	values := []bool{}
	for i := 0; i < g.Size()/2; i++ {
		x := 2 * i
		notX := 2*i + 1
		if component[x] == component[notX] {
			g.MarkNode(x, "rejected")
			g.MarkNode(notX, "rejected")
			t.Note(g.Label(x) + " and " + g.Label(notX) + " are in one component, so each implies the other: no values work")
			return nil
		}
		// Components are numbered in topological order. Make true the literal whose component
		// comes later: nothing it leads to can lead back to its negation.
		value := component[x] > component[notX]
		if value {
			g.MarkNode(x, "path")
			g.MarkNode(notX, "rejected")
			t.Set(g.Label(x), "true")
		} else {
			g.MarkNode(notX, "path")
			g.MarkNode(x, "rejected")
			t.Set(g.Label(x), "false")
		}
		values = append(values, value)
	}
	return values
}

// stronglyConnectedComponents is Kosaraju's algorithm. It returns each node's component, numbered
// from 1 in topological order.
func stronglyConnectedComponents(g *algoviz.Graph, t *algoviz.Tracer) []int {
	incoming := make([][]int, g.Size()) // the graph with every edge reversed
	for _, edge := range g.Edges() {
		incoming[edge.V] = append(incoming[edge.V], edge.U)
	}
	finished := t.Stack("finished", "g")

	t.Set("pass", 1)
	visited := make([]bool, g.Size())
	for start := 0; start < g.Size(); start++ {
		if !visited[start] {
			explore(g, t, start, visited, finished)
		}
	}

	t.Set("pass", 2)
	component := make([]int, g.Size()) // 0 means not assigned yet
	count := 0
	for !finished.Empty() {
		root := finished.Pop()
		if component[root] == 0 {
			count++
			t.Set("components", count)
			collect(g, t, root, count, incoming, component)
		}
	}
	return component
}

// explore is the first pass: depth-first search that stacks each node at the moment it finishes.
func explore(g *algoviz.Graph, t *algoviz.Tracer, u int, visited []bool, finished *algoviz.Stack[int]) {
	t.Enter("explore", "node", g.Label(u))
	visited[u] = true
	g.MarkNode(u, "active")
	for v := range g.Neighbors(u) {
		if !visited[v] {
			explore(g, t, v, visited, finished)
		}
	}
	g.MarkNode(u, "visited")
	finished.Push(u)
	t.Exit()
}

// collect is the second pass: walk edges backwards from u, gathering every unassigned node that
// can reach it.
func collect(g *algoviz.Graph, t *algoviz.Tracer, u, number int, incoming [][]int, component []int) {
	t.Enter("collect", "node", g.Label(u))
	component[u] = number
	g.SetValue(u, float64(number))
	g.MarkNode(u, "done")
	for _, p := range incoming[u] {
		g.Inspect(p, u)
		if component[p] == 0 {
			g.MarkEdge(p, u, "tree")
			collect(g, t, p, number, incoming, component)
		}
	}
	t.Exit()
}

// formula writes the clauses out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)".
func formula(literals, clauses algoviz.JSON) string {
	var parts []string
	for _, clause := range clauses.Items() {
		a := literals.At(node(clause.At(0).Int())).Get("label").Str()
		b := literals.At(node(clause.At(1).Int())).Get("label").Str()
		parts = append(parts, "("+a+" ∨ "+b+")")
	}
	return strings.Join(parts, " ∧ ")
}

// graphSpec returns a directed graph in the standard input shape, which is what the tracer builds
// graphs from. It is written out as JSON text and parsed; labels must not contain quotes or
// backslashes.
func graphSpec(literals algoviz.JSON, edges [][2]int) algoviz.JSON {
	var text strings.Builder
	text.WriteString("{\"directed\": true, \"nodes\": [")
	for k, n := range literals.Items() {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString("{\"label\": \"" + n.Get("label").Str() + "\"")
		if n.Has("x") && n.Has("y") {
			text.WriteString(", \"x\": " + strconv.FormatFloat(n.Get("x").Float(), 'g', -1, 64))
			text.WriteString(", \"y\": " + strconv.FormatFloat(n.Get("y").Float(), 'g', -1, 64))
		}
		text.WriteString("}")
	}
	text.WriteString("], \"edges\": [")
	for k, edge := range edges {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString("[" + strconv.Itoa(edge[0]) + ", " + strconv.Itoa(edge[1]) + "]")
	}
	text.WriteString("]}")
	return algoviz.MustParseJSON(text.String())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	literals := input.Get("literals")
	clauses := input.Get("clauses")
	t.Set("formula", formula(literals, clauses))
	satisfy(t.Graph("g", graphSpec(literals, implications(clauses))), t)
}
