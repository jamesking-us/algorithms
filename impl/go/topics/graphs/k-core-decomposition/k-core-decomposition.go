// k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core.
package kcoredecomposition

import (
	"strconv"

	"algoviz"
)

// coreNumbers returns the core number of every node: the largest k for which it belongs to the k-core.
//
// The k-core is what is left of an undirected graph after nodes with fewer than k neighbours are removed,
// again and again, until none is left.
func coreNumbers(g *algoviz.Graph, cores *algoviz.Grid, t *algoviz.Tracer) []int {
	n := g.Size()
	degree := make([]int, n)
	for _, e := range g.Edges() {
		degree[e.U] += 1
		degree[e.V] += 1
	}
	for u := 0; u < n; u++ {
		g.SetValue(u, float64(degree[u]))
	}
	removed := make([]bool, n)
	core := make([]int, n)
	peel := t.Queue("peel", "g")
	remaining := n
	k := 0
	for remaining > 0 {
		k += 1
		t.Set("k", k)
		queued := make([]bool, n)
		for u := 0; u < n; u++ {
			if !removed[u] && degree[u] < k {
				queued[u] = true
				g.MarkNode(u, "frontier")
				peel.Push(u)
			}
		}
		for !peel.Empty() {
			u := peel.Pop()
			removed[u] = true
			remaining -= 1
			core[u] = k - 1 // u survived into the (k-1)-core but not into the k-core
			cores.Set(0, u, core[u])
			g.ClearValue(u)
			g.MarkNode(u, "visited")
			for v := range g.Neighbors(u) {
				if !removed[v] {
					g.MarkEdge(u, v, "rejected")
					degree[v] -= 1
					g.SetValue(v, float64(degree[v]))
					if degree[v] < k && !queued[v] {
						queued[v] = true
						g.MarkNode(v, "frontier")
						peel.Push(v)
					}
				}
			}
		}
	}

	innermost := 0
	for u := 0; u < n; u++ {
		innermost = max(innermost, core[u])
	}
	t.Note("The innermost core is the " + strconv.Itoa(innermost) + "-core: every node in it has at least " + strconv.Itoa(innermost) +
		" neighbours in it")
	for u := 0; u < n; u++ {
		if core[u] == innermost {
			g.MarkNode(u, "target")
		}
	}
	for _, e := range g.Edges() {
		if core[e.U] == innermost && core[e.V] == innermost {
			g.MarkEdge(e.U, e.V, "target")
		}
	}
	return core
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "To peel")
	t.Legend("visited", "Peeled")
	t.Legend("rejected", "Removed")
	t.Legend("target", "Innermost core")
	g := t.Graph("g", input.Get("graph"))
	var labels []string
	for u := 0; u < g.Size(); u++ {
		labels = append(labels, g.Label(u))
	}
	cores := t.Table("cores", []string{"core"}, labels)
	coreNumbers(g, cores, t)
}
