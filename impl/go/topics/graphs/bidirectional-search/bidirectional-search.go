// Bidirectional search: breadth-first search from both ends at once, until the two meet.
package bidirectionalsearch

import (
	"slices"
	"strconv"

	"algoviz"
)

// side is one of the two searches: its queue, what it has reached, and how it got there.
type side struct {
	queue     *algoviz.Queue[int]
	parent    []int
	dist      []int  // -1: not reached by this search
	finished  string // the state its processed nodes are shown in
	processed int    // how many nodes it has taken out of its queue
}

func newSide(g *algoviz.Graph, t *algoviz.Tracer, name string, start int, finished string) *side {
	s := &side{queue: t.Queue(name, "g"), parent: make([]int, g.Size()), dist: make([]int, g.Size()),
		finished: finished}
	for i := range s.parent {
		s.parent[i] = -1
		s.dist[i] = -1
	}
	s.dist[start] = 0
	g.SetValue(start, 0)
	g.MarkNode(start, "frontier")
	s.queue.Push(start)
	return s
}

// expandLayer processes every node now in the queue: one whole layer. It returns the edge u, v on
// which this search first touches a node of the other one, and whether there is one.
func expandLayer(g *algoviz.Graph, s, other *side) (int, int, bool) {
	for count := s.queue.Len(); count > 0; count-- {
		u := s.queue.Pop()
		s.processed++
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			if other.dist[v] != -1 {
				return u, v, true // v belongs to the other search: the two have met
			}
			if s.dist[v] == -1 {
				s.dist[v] = s.dist[u] + 1
				s.parent[v] = u
				g.SetValue(v, float64(s.dist[v]))
				g.MarkEdge(u, v, "tree")
				g.MarkNode(v, "frontier")
				s.queue.Push(v)
			}
		}
		g.MarkNode(u, s.finished)
	}
	return 0, 0, false
}

// walkBack returns the nodes from node back to where this search started.
func walkBack(s *side, node int) []int {
	nodes := []int{node}
	for s.parent[nodes[len(nodes)-1]] != -1 {
		nodes = append(nodes, s.parent[nodes[len(nodes)-1]])
	}
	return nodes
}

// findPath returns the nodes of a shortest path from source to target, or an empty list if there
// is none.
func findPath(g *algoviz.Graph, t *algoviz.Tracer, source, target int) []int {
	if source == target {
		g.MarkNode(source, "path")
		return []int{source}
	}
	forward := newSide(g, t, "forward", source, "visited")
	backward := newSide(g, t, "backward", target, "done")

	met := false
	var meetU, meetV int
	turn := forward
	waiting := backward
	for !met && !turn.queue.Empty() && !waiting.queue.Empty() {
		meetU, meetV, met = expandLayer(g, turn, waiting)
		t.Set("nodes processed", forward.processed+backward.processed)
		turn, waiting = waiting, turn
	}
	if !met {
		t.Note("One search has nothing left to explore, so no path joins the two ends")
		return nil
	}

	// The meeting edge has one end in each search: a was reached from the source, b from the target.
	forwardFound := forward.dist[meetU] != -1
	a, b := meetV, meetU
	if forwardFound {
		a, b = meetU, meetV
	}
	path := walkBack(forward, a)
	slices.Reverse(path)
	path = append(path, walkBack(backward, b)...)
	t.Note("The searches meet on edge " + g.Label(a) + " – " + g.Label(b) + ": " + strconv.Itoa(forward.dist[a]) +
		" + 1 + " + strconv.Itoa(backward.dist[b]) + " = " + strconv.Itoa(len(path)-1) + " edges")
	for k := range path {
		g.MarkNode(path[k], "path")
		if k+1 < len(path) {
			g.MarkEdge(path[k], path[k+1], "path")
		}
	}
	return path
}

// nodesProcessedByPlainSearch returns how many nodes ordinary breadth-first search from the source
// takes out of its queue before it reaches the target, or before it gives up. It runs untraced,
// for comparison.
func nodesProcessedByPlainSearch(g *algoviz.Graph, source, target int) int {
	adjacent := make([][]int, g.Size())
	for _, edge := range g.Edges() {
		adjacent[edge.U] = append(adjacent[edge.U], edge.V)
		adjacent[edge.V] = append(adjacent[edge.V], edge.U)
	}
	seen := make([]bool, g.Size())
	seen[source] = true
	queue := []int{source}
	processed := 0
	for processed < len(queue) && !seen[target] {
		u := queue[processed]
		processed++
		for _, v := range adjacent[u] {
			if !seen[v] {
				seen[v] = true
				queue = append(queue, v)
			}
		}
	}
	return processed
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	g := t.Graph("g", input.Get("graph"))
	source := input.Get("source").Int()
	target := input.Get("target").Int()
	findPath(g, t, source, target)
	plain := nodesProcessedByPlainSearch(g, source, target)
	t.Note("Breadth-first search from " + g.Label(source) + " alone would have processed " +
		strconv.Itoa(plain) + " nodes to learn the same")
}
