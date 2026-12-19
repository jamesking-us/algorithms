// Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it.
package treediameter

import "algoviz"

// farthest runs a breadth-first search of the tree from start, adding up edge weights along the way.
//
// Returns the farthest node (the first in node order if several tie), every node's distance and every node's
// parent on its path from start. In a tree each node has exactly one such path, so the first distance found for
// a node is its only one.
func farthest(g *algoviz.Graph, queue *algoviz.Queue[int], start int) (far int, distance, parent []int) {
	n := g.Size()
	distance = make([]int, n)
	parent = make([]int, n)
	for i := 0; i < n; i++ {
		distance[i] = -1
		parent[i] = -1
	}
	distance[start] = 0
	g.SetValue(start, 0)
	g.MarkNode(start, "pivot")
	queue.Push(start)
	for !queue.Empty() {
		u := queue.Pop()
		if u != start {
			g.MarkNode(u, "visited")
		}
		for v := range g.Neighbors(u) {
			if distance[v] == -1 {
				distance[v] = distance[u] + int(g.Weight(u, v))
				parent[v] = u
				g.SetValue(v, float64(distance[v]))
				g.MarkEdge(u, v, "tree")
				g.MarkNode(v, "frontier")
				queue.Push(v)
			}
		}
	}
	far = start
	for v := 0; v < n; v++ {
		if distance[v] > distance[far] {
			far = v
		}
	}
	g.MarkNode(far, "target")
	return far, distance, parent
}

// treeDiameter returns the length of the longest path in the tree and the path itself, as a list of nodes.
func treeDiameter(g *algoviz.Graph, t *algoviz.Tracer, start int) (int, []int) {
	queue := t.Queue("queue", "g")
	end, _, firstParent := farthest(g, queue, start)
	t.Note(g.Label(end) + " is farthest from " + g.Label(start) +
		", so it is one end of a longest path. Search again from " + g.Label(end))
	for v := 0; v < g.Size(); v++ {
		g.ClearValue(v)
		if v != end {
			g.MarkNode(v, "idle")
		}
		if firstParent[v] != -1 {
			g.MarkEdge(firstParent[v], v, "idle")
		}
	}

	other, distance, parent := farthest(g, queue, end)
	path := []int{other}
	g.MarkNode(other, "path")
	for path[len(path)-1] != end {
		v := path[len(path)-1]
		g.MarkEdge(parent[v], v, "path")
		g.MarkNode(parent[v], "path")
		path = append(path, parent[v])
	}
	t.Set("diameter", distance[other])
	return distance[other], path
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Start")
	t.Legend("target", "Farthest")
	treeDiameter(t.Graph("g", input.Get("graph")), t, input.Get("start").Int())
}
