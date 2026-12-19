// Strongly connected components (Kosaraju's algorithm): two depth-first passes.
package stronglyconnectedcomponents

import "algoviz"

// label returns the component number of each node. Components are numbered from 1 as they are
// found.
func label(g *algoviz.Graph, t *algoviz.Tracer) []int {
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

// explore is the first pass: ordinary depth-first search that stacks each node at the moment it
// finishes.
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
		} else if component[p] != number {
			g.MarkEdge(p, u, "rejected") // p is in an earlier component: this edge runs between two
		}
	}
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	label(t.Graph("g", input.Get("graph")), t)
}
