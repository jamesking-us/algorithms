// Beam search: breadth-first search that keeps only the few most promising states at each level.
package beamsearch

import (
	"slices"
	"strconv"

	"algoviz"
)

// search searches outwards from start one level at a time, keeping at each level only the width states
// that look closest to the goal by the estimate guess. Returns a path to the goal, or an empty slice
// if the beam runs dry: the states that would have led there were dropped on the way.
func search(graph *algoviz.Graph, guess []int, start, goal, width int, t *algoviz.Tracer) []int {
	beam := t.Queue("beam", "map")
	candidates := t.PriorityQueue("candidates", "map")
	seen := make([]bool, graph.Size())
	parent := make([]int, graph.Size())
	for i := range parent {
		parent[i] = -1
	}
	seen[start] = true
	beam.Push(start)
	graph.MarkNode(start, "active")
	level := 0
	if start == goal {
		return goalPath(graph, parent, start, goal, level, t)
	}
	for !beam.Empty() {
		level++
		t.Set("level", level)
		// Every state in the beam proposes the states one step on that have not been seen before.
		for !beam.Empty() {
			u := beam.Pop()
			graph.MarkNode(u, "visited")
			for v := range graph.Neighbors(u) {
				if !seen[v] {
					seen[v] = true
					parent[v] = u
					candidates.Push(v, float64(guess[v]))
					graph.MarkNode(v, "frontier")
				}
			}
		}
		// Only the best width of them go on; the rest are dropped for good.
		kept := 0
		for !candidates.Empty() {
			v := candidates.Pop()
			if kept < width {
				kept++
				beam.Push(v)
				graph.MarkNode(v, "active")
				graph.MarkEdge(parent[v], v, "tree")
				if v == goal {
					return goalPath(graph, parent, start, goal, level, t)
				}
			} else {
				graph.MarkNode(v, "rejected")
			}
		}
	}
	t.Note("The beam is empty after " + strconv.Itoa(level) + " levels: every way to the goal went through a state that was dropped")
	return []int{}
}

// goalPath follows the parents back from the goal and marks the path found.
func goalPath(graph *algoviz.Graph, parent []int, start, goal, level int, t *algoviz.Tracer) []int {
	path := []int{goal}
	for path[len(path)-1] != start {
		path = append(path, parent[path[len(path)-1]])
	}
	slices.Reverse(path)
	for k := range path {
		graph.MarkNode(path[k], "path")
		if k > 0 {
			graph.MarkEdge(path[k-1], path[k], "path")
		}
	}
	t.Note("The goal entered the beam at level " + strconv.Itoa(level) + ": a path of " + strconv.Itoa(len(path)-1) + " steps")
	return path
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	graph := t.Graph("map", input.Get("map"))
	guess := input.Get("guess").Ints()
	for node := 0; node < graph.Size(); node++ {
		graph.SetValue(node, float64(guess[node]))
	}
	goal := input.Get("goal").Int()
	graph.MarkNode(goal, "target")
	search(graph, guess, input.Get("start").Int(), goal, input.Get("width").Int(), t)
}
