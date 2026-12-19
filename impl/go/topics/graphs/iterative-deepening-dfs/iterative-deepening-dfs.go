// Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until
// one finds the target.
package iterativedeepeningdfs

import (
	"slices"

	"algoviz"
)

// deepening holds depth-limited searches from one source. Each remembers only the path it is on.
type deepening struct {
	g       *algoviz.Graph
	t       *algoviz.Tracer
	target  int
	beyond  [][]int // untraced: is there anything past a node?
	onPath  []bool
	visits  []int // how often each node has been visited, over all rounds
	touched []int // the nodes marked in this round

	total  int
	path   []int // filled in backwards once the target is found
	cutOff bool
}

func newDeepening(g *algoviz.Graph, t *algoviz.Tracer, target int) *deepening {
	d := &deepening{g: g, t: t, target: target, beyond: make([][]int, g.Size()), onPath: make([]bool, g.Size()),
		visits: make([]int, g.Size())}
	for _, edge := range g.Edges() {
		d.beyond[edge.U] = append(d.beyond[edge.U], edge.V)
		if !g.Directed() {
			d.beyond[edge.V] = append(d.beyond[edge.V], edge.U)
		}
	}
	return d
}

// search is depth-first search from u that goes at most budget more edges and never revisits its
// own path. It returns whether it reached the target, and sets cutOff if it stopped at a node with
// more beyond it.
func (d *deepening) search(u, budget int) bool {
	g := d.g
	d.t.Enter("search", "node", g.Label(u), "budget", budget)
	d.visits[u]++
	d.total++
	g.SetValue(u, float64(d.visits[u]))
	if u == d.target {
		d.path = append(d.path, u)
		d.t.Exit()
		return true
	}
	d.touched = append(d.touched, u)
	if budget == 0 {
		if slices.ContainsFunc(d.beyond[u], func(v int) bool { return !d.onPath[v] }) {
			d.cutOff = true // the limit stopped us here: a deeper round may find more
			g.MarkNode(u, "frontier")
		} else {
			g.MarkNode(u, "visited")
		}
		d.t.Exit()
		return false
	}

	g.MarkNode(u, "active")
	d.onPath[u] = true
	for v := range g.Neighbors(u) {
		if !d.onPath[v] {
			g.MarkEdge(u, v, "tree")
			if d.search(v, budget-1) {
				d.path = append(d.path, u)
				d.t.Exit()
				return true
			}
			g.MarkEdge(u, v, "idle")
		}
	}
	d.onPath[u] = false
	g.MarkNode(u, "visited")
	d.t.Exit()
	return false
}

// clear forgets this round's marks before the next round starts again from the source.
func (d *deepening) clear() {
	for _, u := range d.touched {
		d.g.MarkNode(u, "idle")
	}
	d.touched = d.touched[:0]
}

// search returns a fewest-edges path from source to target (empty if there is none) and the
// number of nodes visited.
func search(g *algoviz.Graph, t *algoviz.Tracer, source, target int) ([]int, int) {
	d := newDeepening(g, t, target)
	g.MarkNode(target, "target")
	limit := 0
	for {
		t.Set("limit", limit)
		before := d.total
		d.cutOff = false
		found := d.search(source, limit)
		t.Set("visited this round", d.total-before)
		t.Set("visited in all", d.total)
		if found {
			path := slices.Clone(d.path)
			slices.Reverse(path)
			for k := range path {
				g.MarkNode(path[k], "path")
				if k > 0 {
					g.MarkEdge(path[k-1], path[k], "path")
				}
			}
			return path, d.total
		}
		if !d.cutOff {
			t.Note("Nothing was cut off by the limit, so every reachable node has been seen: there is no route")
			return nil, d.total
		}
		d.clear()
		limit++
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Graph("g", input.Get("graph")), t, input.Get("source").Int(), input.Get("target").Int())
}
