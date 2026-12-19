// IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go,
// raising the bound each time.
package idastar

import (
	"slices"

	"algoviz"
)

// boundedSearch holds depth-first searches from one source, each cut off where cost so far plus
// estimate exceeds a bound.
type boundedSearch struct {
	g        *algoviz.Graph
	t        *algoviz.Tracer
	estimate *algoviz.Grid // one row: the estimated cost from each node to the goal
	goal     int
	onPath   []bool
	touched  []int // the nodes shown in this round

	path         []int // filled in backwards once the goal is found
	nextBound    int   // the smallest f that went over the bound in this round
	hasNextBound bool  // whether anything went over the bound in this round
	expanded     int
	routeCost    int // what the route found costs
}

// search is depth-first search from u, reached at this cost, that never revisits its own path. It
// returns whether it reached the goal.
func (s *boundedSearch) search(u, cost, bound int) bool {
	g := s.g
	h := s.estimate.Get(0, u)
	f := cost + h
	g.SetValue(u, float64(f))
	if !slices.Contains(s.touched, u) {
		s.touched = append(s.touched, u)
	}
	if f > bound {
		g.MarkNode(u, "rejected") // over the bound: this round goes no further here
		if !s.hasNextBound || f < s.nextBound {
			s.nextBound = f
			s.hasNextBound = true
			s.t.Set("next bound", f)
		}
		return false
	}
	if u == s.goal {
		s.path = append(s.path, u)
		s.routeCost = cost
		return true
	}

	g.MarkNode(u, "active")
	s.onPath[u] = true
	s.expanded++
	for v := range g.Neighbors(u) {
		if !s.onPath[v] {
			g.MarkEdge(u, v, "tree")
			if s.search(v, cost+int(g.Weight(u, v)), bound) {
				s.path = append(s.path, u)
				return true
			}
			g.MarkEdge(u, v, "idle")
		}
	}
	s.onPath[u] = false
	g.MarkNode(u, "visited")
	return false
}

// clear wipes this round's numbers and marks before the next round starts again from the source.
func (s *boundedSearch) clear() {
	for _, u := range s.touched {
		s.g.ClearValue(u)
		if u == s.goal {
			s.g.MarkNode(u, "target")
		} else {
			s.g.MarkNode(u, "idle")
		}
	}
	s.touched = s.touched[:0]
}

// findPath returns the nodes of a cheapest path from source to goal (empty if there is none), the
// number of rounds, and the number of node expansions over all rounds.
func findPath(g *algoviz.Graph, t *algoviz.Tracer, estimate *algoviz.Grid, source, goal int) ([]int, int, int) {
	s := &boundedSearch{g: g, t: t, estimate: estimate, goal: goal, onPath: make([]bool, g.Size())}
	g.MarkNode(goal, "target")
	bound := estimate.Get(0, source)
	rounds := 0
	for {
		rounds++
		t.Set("round", rounds)
		t.Set("bound", bound)
		s.hasNextBound = false
		t.Set("next bound", nil)
		found := s.search(source, 0, bound)
		t.Set("expanded", s.expanded)
		if found {
			path := slices.Clone(s.path)
			slices.Reverse(path)
			for k := range path {
				g.MarkNode(path[k], "path")
				if k > 0 {
					g.MarkEdge(path[k-1], path[k], "path")
				}
			}
			t.Set("route cost", s.routeCost)
			return path, rounds, s.expanded
		}
		if !s.hasNextBound {
			t.Note("Nothing went over the bound, so every route has been tried: there is no route to the goal")
			return nil, rounds, s.expanded
		}
		s.clear()
		bound = s.nextBound
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	g := t.Graph("g", input.Get("graph"))
	estimate := t.Grid("estimate", input.Get("estimate"))
	findPath(g, t, estimate, input.Get("source").Int(), input.Get("goal").Int())
}
