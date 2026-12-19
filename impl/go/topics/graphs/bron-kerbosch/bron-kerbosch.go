// Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph.
package bronkerbosch

import (
	"slices"
	"strings"

	"algoviz"
)

// finder is the recursive search. Sets of nodes are lists in increasing node order.
type finder struct {
	g        *algoviz.Graph
	t        *algoviz.Tracer
	found    *algoviz.Text
	adjacent [][]bool
	shown    []string // the mark each node has on screen
	cliques  [][]int
}

func newFinder(g *algoviz.Graph, t *algoviz.Tracer, found *algoviz.Text) *finder {
	f := &finder{g: g, t: t, found: found}
	f.adjacent = make([][]bool, g.Size())
	for i := range f.adjacent {
		f.adjacent[i] = make([]bool, g.Size())
	}
	for _, e := range g.Edges() {
		f.adjacent[e.U][e.V] = true
		f.adjacent[e.V][e.U] = true
	}
	f.shown = make([]string, g.Size())
	for i := range f.shown {
		f.shown[i] = "idle"
	}
	return f
}

// show colours the nodes of R, P and X and the pivot, changing only the marks that differ.
func (f *finder) show(r, p, x []int, pivot int) {
	for v := 0; v < f.g.Size(); v++ {
		var state string
		switch {
		case v == pivot:
			state = "pivot"
		case slices.Contains(r, v):
			state = "path"
		case slices.Contains(p, v):
			state = "frontier"
		case slices.Contains(x, v):
			state = "rejected"
		default:
			state = "idle"
		}
		if f.shown[v] != state {
			f.shown[v] = state
			f.g.MarkNode(v, state)
		}
	}
}

func (f *finder) joined(nodes []int, sep string) string {
	var labels []string
	for _, v := range nodes {
		labels = append(labels, f.g.Label(v))
	}
	return strings.Join(labels, sep)
}

func (f *finder) names(nodes []int) string {
	return "{" + f.joined(nodes, ", ") + "}"
}

// choosePivot is the node of P or X with the most neighbours in P (the first in node order on a tie).
func (f *finder) choosePivot(p, x []int) int {
	candidates := slices.Clone(p)
	candidates = append(candidates, x...)
	slices.Sort(candidates)
	pivot := -1
	most := -1
	for _, u := range candidates {
		count := 0
		for _, v := range p {
			if f.adjacent[u][v] {
				count += 1
			}
		}
		if count > most {
			pivot = u
			most = count
		}
	}
	return pivot
}

func filter(items []int, keep func(int) bool) []int {
	result := []int{}
	for _, item := range items {
		if keep(item) {
			result = append(result, item)
		}
	}
	return result
}

// expand reports every maximal clique that contains all of R, some of P and none of X.
//
// R is a clique; P holds the nodes that could extend it and X those that could too but whose
// cliques have all been reported already.
func (f *finder) expand(r, p, x []int) {
	g, t := f.g, f.t
	t.Enter("expand", "R", f.names(r), "P", f.names(p), "X", f.names(x))
	if len(p) == 0 && len(x) == 0 {
		f.show(r, p, x, -1)
		f.cliques = append(f.cliques, slices.Clone(r))
		for _, v := range r {
			g.MarkNode(v, "done")
			f.shown[v] = "done"
		}
		f.found.Append("{" + f.joined(r, ",") + "} ")
	} else if len(p) == 0 {
		f.show(r, p, x, -1) // everything that could extend R is in X: these cliques were reported already
	} else {
		pivot := f.choosePivot(p, x)
		f.show(r, p, x, pivot)
		// Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
		branches := filter(p, func(c int) bool { return !f.adjacent[pivot][c] })
		for _, v := range branches {
			nextR := slices.Clone(r)
			nextR = append(nextR, v)
			slices.Sort(nextR)
			nextP := filter(p, func(w int) bool { return f.adjacent[v][w] })
			nextX := filter(x, func(w int) bool { return f.adjacent[v][w] })
			f.expand(nextR, nextP, nextX)
			p = filter(p, func(w int) bool { return w != v })
			grown := slices.Clone(x)
			grown = append(grown, v)
			slices.Sort(grown)
			x = grown
			f.show(r, p, x, pivot)
		}
	}
	t.Exit()
}

// maximalCliques returns every maximal clique, each as a list of nodes in increasing order, in the
// order they are found.
func maximalCliques(g *algoviz.Graph, t *algoviz.Tracer) [][]int {
	f := newFinder(g, t, t.Text("cliques", ""))
	var all []int
	for v := 0; v < g.Size(); v++ {
		all = append(all, v)
	}
	f.expand(nil, all, nil)
	return f.cliques
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "In R (the clique)")
	t.Legend("frontier", "In P (candidates)")
	t.Legend("rejected", "In X (excluded)")
	t.Legend("done", "Maximal clique")
	maximalCliques(t.Graph("g", input.Get("graph")), t)
}
