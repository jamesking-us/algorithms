// Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before.
package yenkshortestpaths

import (
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// cheapestPath is Dijkstra's algorithm on what is left of the graph: the cheapest path from source
// to target, or an empty list.
//
// The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
func cheapestPath(g *algoviz.Graph, source, target int, removedNode []bool, removedEdge [][]bool) []int {
	n := g.Size()
	dist := make([]float64, n)
	parent := make([]int, n)
	for i := 0; i < n; i++ {
		dist[i] = math.Inf(1)
		parent[i] = -1
	}
	done := make([]bool, n)
	dist[source] = 0
	for {
		u := -1
		for v := 0; v < n; v++ {
			if !done[v] && !removedNode[v] && dist[v] < math.Inf(1) && (u == -1 || dist[v] < dist[u]) {
				u = v
			}
		}
		if u == -1 || u == target {
			break
		}
		done[u] = true
		for v := range g.Neighbors(u) {
			if removedNode[v] || removedEdge[u][v] {
				continue
			}
			candidate := dist[u] + g.Weight(u, v)
			if candidate < dist[v] {
				dist[v] = candidate
				parent[v] = u
			}
		}
	}
	var path []int
	if math.IsInf(dist[target], 1) {
		return path
	}
	path = append(path, target)
	for path[len(path)-1] != source {
		path = append(path, parent[path[len(path)-1]])
	}
	slices.Reverse(path)
	return path
}

func pathCost(g *algoviz.Graph, path []int) int {
	total := 0.0
	for i := 0; i < len(path)-1; i++ {
		total += g.Weight(path[i], path[i+1])
	}
	return int(total)
}

// describe gives the path as its node labels, e.g. "C-E-F-H (cost 5)".
func describe(g *algoviz.Graph, path []int) string {
	var labels []string
	for _, v := range path {
		labels = append(labels, g.Label(v))
	}
	return strings.Join(labels, "-") + " (cost " + strconv.Itoa(pathCost(g, path)) + ")"
}

type yen struct {
	g          *algoviz.Graph
	t          *algoviz.Tracer
	found      [][]int // the paths found so far, cheapest first
	candidates [][]int // every candidate ever offered: its number is its place here
	queue      *algoviz.PriorityQueue[int]
	inFound    [][]bool // edges on a path found so far
}

func newYen(g *algoviz.Graph, t *algoviz.Tracer) *yen {
	return &yen{g: g, t: t, queue: t.PriorityQueue("candidates"), inFound: square(g.Size())}
}

func square(n int) [][]bool {
	m := make([][]bool, n)
	for i := range m {
		m[i] = make([]bool, n)
	}
	return m
}

func (y *yen) accept(path []int) {
	g := y.g
	y.found = append(y.found, path)
	for i := 0; i < len(path)-1; i++ {
		y.inFound[path[i]][path[i+1]] = true
		if !g.Directed() {
			y.inFound[path[i+1]][path[i]] = true
		}
		g.MarkEdge(path[i], path[i+1], "path")
	}
	y.t.Set("path "+strconv.Itoa(len(y.found)), describe(g, path))
}

// restore puts an edge back as it was: part of a path found, or plain.
func (y *yen) restore(u, v int) {
	if y.inFound[u][v] {
		y.g.MarkEdge(u, v, "path")
	} else {
		y.g.MarkEdge(u, v, "idle")
	}
}

// spur leaves the previous path at its node i, and finds the cheapest way to the target that is
// not a path found already.
func (y *yen) spur(previous []int, i, target int) {
	g, t := y.g, y.t
	n := g.Size()
	root := slices.Clone(previous[:i+1])
	spurNode := previous[i]
	removedNode := make([]bool, n)
	removedEdge := square(n)
	// The root path may not be crossed again, and no found path that shares the root may be followed onwards.
	for _, v := range root[:len(root)-1] {
		removedNode[v] = true
	}
	for _, path := range y.found {
		if len(path) > i+1 && slices.Equal(path[:i+1], root) {
			removedEdge[path[i]][path[i+1]] = true
		}
	}

	g.MarkNode(spurNode, "pivot")
	for k := 0; k < i; k++ {
		g.MarkNode(root[k], "rejected")
		g.MarkEdge(root[k], root[k+1], "tree")
	}
	var removed [][2]int
	for u := 0; u < n; u++ {
		for v := 0; v < n; v++ {
			if removedEdge[u][v] {
				removed = append(removed, [2]int{u, v})
			}
		}
	}
	for _, edge := range removed {
		g.MarkEdge(edge[0], edge[1], "rejected")
	}

	detour := cheapestPath(g, spurNode, target, removedNode, removedEdge)
	if len(detour) > 0 {
		for k := 0; k < len(detour)-1; k++ {
			g.MarkEdge(detour[k], detour[k+1], "frontier")
		}
		whole := slices.Clone(root[:len(root)-1])
		whole = append(whole, detour...)
		if slices.ContainsFunc(y.candidates, func(c []int) bool { return slices.Equal(c, whole) }) {
			t.Note("Spur from " + g.Label(spurNode) + " gives " + describe(g, whole) + " again: it is already a candidate")
		} else {
			y.candidates = append(y.candidates, whole)
			y.queue.Push(len(y.candidates), float64(pathCost(g, whole)))
			t.Note("Spur from " + g.Label(spurNode) + ": candidate " + strconv.Itoa(len(y.candidates)) + " is " + describe(g, whole))
		}
		for k := 0; k < len(detour)-1; k++ {
			y.restore(detour[k], detour[k+1])
		}
	} else {
		t.Note("Spur from " + g.Label(spurNode) + ": with those edges removed the target cannot be reached")
	}

	for _, edge := range removed {
		y.restore(edge[0], edge[1])
	}
	for k := 0; k < i; k++ {
		g.MarkNode(root[k], "idle")
		y.restore(root[k], root[k+1])
	}
	g.MarkNode(spurNode, "idle")
}

// kShortest returns up to k loopless paths from source to target, cheapest first.
func kShortest(g *algoviz.Graph, t *algoviz.Tracer, source, target, k int) [][]int {
	search := newYen(g, t)
	g.MarkNode(target, "target")
	nothingRemoved := make([]bool, g.Size())
	noEdgeRemoved := square(g.Size())
	first := cheapestPath(g, source, target, nothingRemoved, noEdgeRemoved)
	if len(first) == 0 {
		t.Note("The target cannot be reached at all")
		return search.found
	}
	search.accept(first)
	for len(search.found) < k {
		previous := search.found[len(search.found)-1]
		for i := 0; i < len(previous)-1; i++ {
			search.spur(previous, i, target)
		}
		if search.queue.Empty() {
			t.Note("No candidates are left: there are only " + strconv.Itoa(len(search.found)) + " loopless paths")
			break
		}
		best := search.queue.Pop()
		search.accept(search.candidates[best-1])
	}
	return search.found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Spur node")
	t.Legend("tree", "Root path")
	t.Legend("rejected", "Removed")
	t.Legend("frontier", "Detour")
	t.Legend("path", "Path found")
	g := t.Graph("g", input.Get("graph"))
	kShortest(g, t, input.Get("source").Int(), input.Get("target").Int(), input.Get("k").Int())
}
