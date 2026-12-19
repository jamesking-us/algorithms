// Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node.
package betweennesscentrality

import "algoviz"

const distanceRow, pathsRow, dependencyRow = 0, 1, 2 // the rows of the table

// betweenness returns the betweenness centrality of every node of an unweighted, undirected graph.
//
// The search from each source is shown step by step for the first shown sources; for the others only
// the totals are.
func betweenness(g *algoviz.Graph, counts *algoviz.Grid, t *algoviz.Tracer, shown int) []float64 {
	n := g.Size()
	centrality := make([]float64, n)
	for v := 0; v < n; v++ {
		g.SetValue(v, 0)
	}
	queue := t.Queue("queue", "g")
	order := t.Stack("order", "g")
	for s := 0; s < n; s++ {
		if s == shown {
			t.Note("The other sources work the same way. From here on only the totals are shown")
			for v := 0; v < n; v++ {
				for _, row := range []int{distanceRow, pathsRow, dependencyRow} {
					counts.Clear(row, v)
				}
			}
		}
		t.Set("source", g.Label(s))
		if s >= shown {
			t.Pause()
		}
		dependency := singleSource(g, counts, queue, order, s)
		if s >= shown {
			t.Resume()
		}
		for v := 0; v < n; v++ {
			if v != s && dependency[v] > 0 {
				centrality[v] += dependency[v]
				g.SetValue(v, centrality[v])
			}
		}
	}
	// Each pair u, v was counted twice: once from u and once from v.
	for v := 0; v < n; v++ {
		centrality[v] /= 2
		g.SetValue(v, centrality[v])
	}
	t.Note("Every pair was counted from both ends, so each total is halved")
	highest := 0.0
	for v := 0; v < n; v++ {
		highest = max(highest, centrality[v])
	}
	for v := 0; v < n; v++ {
		if highest > 0 && centrality[v] == highest {
			g.MarkNode(v, "target")
		}
	}
	return centrality
}

// singleSource runs a breadth-first search from s, then works out the dependency of s on every
// node, farthest nodes first.
func singleSource(g *algoviz.Graph, counts *algoviz.Grid, queue *algoviz.Queue[int], order *algoviz.Stack[int], s int) []float64 {
	n := g.Size()
	distance := make([]int, n)
	for i := range distance {
		distance[i] = -1
	}
	paths := make([]int, n) // the number of shortest paths from s
	dependency := make([]float64, n)
	before := make([][]int, n) // the nodes just before each node on its shortest paths from s
	for v := 0; v < n; v++ {
		counts.Clear(distanceRow, v)
		counts.Set(pathsRow, v, 0)
		counts.SetReal(dependencyRow, v, 0.0)
	}

	g.MarkNode(s, "pivot")
	distance[s] = 0
	paths[s] = 1
	counts.Set(distanceRow, s, 0)
	counts.Set(pathsRow, s, 1)
	queue.Push(s)
	for !queue.Empty() {
		v := queue.Pop()
		order.Push(v)
		if v != s {
			g.MarkNode(v, "visited")
		}
		for w := range g.Neighbors(v) {
			if distance[w] < 0 {
				distance[w] = distance[v] + 1
				counts.Set(distanceRow, w, distance[w])
				g.MarkNode(w, "frontier")
				queue.Push(w)
			}
			if distance[w] == distance[v]+1 {
				paths[w] += paths[v] // every shortest path to v, extended by the edge to w
				counts.Set(pathsRow, w, paths[w])
				before[w] = append(before[w], v)
				g.MarkEdge(v, w, "tree")
			}
		}
	}

	// Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
	for !order.Empty() {
		w := order.Pop()
		counts.SetReal(dependencyRow, w, dependency[w])
		for _, v := range before[w] {
			dependency[v] += float64(paths[v]) / float64(paths[w]) * (1.0 + dependency[w])
		}
		if w != s {
			g.MarkNode(w, "done")
		}
	}

	for v := 0; v < n; v++ {
		g.MarkNode(v, "idle")
		for _, w := range before[v] {
			g.MarkEdge(w, v, "idle")
		}
	}
	return dependency
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Source")
	t.Legend("target", "Most central")
	g := t.Graph("g", input.Get("graph"))
	var labels []string
	for v := 0; v < g.Size(); v++ {
		labels = append(labels, g.Label(v))
	}
	counts := t.Table("counts", []string{"distance", "paths", "dependency"}, labels)
	betweenness(g, counts, t, input.Get("shown").Int())
}
