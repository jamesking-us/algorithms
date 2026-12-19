// Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end.
package hamiltonianpath

import "algoviz"

// search holds the path built so far, kept on a stack, and which nodes it already visits.
type search struct {
	g      *algoviz.Graph
	t      *algoviz.Tracer
	cycle  bool // whether the path must also close up into a cycle
	stack  *algoviz.Stack[int]
	path   []int
	onPath []bool
}

func newSearch(g *algoviz.Graph, t *algoviz.Tracer, cycle bool) *search {
	return &search{g: g, t: t, cycle: cycle, stack: t.Stack("path", "g"), onPath: make([]bool, g.Size())}
}

// extend adds u to the path and tries to finish it from there. If that fails, it takes u off
// again and returns false.
func (s *search) extend(u int) bool {
	g := s.g
	if len(s.path) > 0 {
		g.MarkEdge(s.path[len(s.path)-1], u, "path")
	}
	s.path = append(s.path, u)
	s.onPath[u] = true
	s.stack.Push(u)
	if len(s.path) == 1 {
		g.MarkNode(u, "pivot")
	} else {
		g.MarkNode(u, "path")
	}

	if len(s.path) == g.Size() {
		if !s.cycle {
			return true
		}
		for v := range g.Neighbors(u) {
			if v == s.path[0] {
				g.MarkEdge(u, v, "path") // the edge back to the start closes the cycle
				return true
			}
		}
	} else {
		for v := range g.Neighbors(u) {
			if !s.onPath[v] && s.extend(v) {
				return true
			}
		}
	}

	// A dead end: no way on from u reaches every node. Step back.
	s.stack.Pop()
	s.onPath[u] = false
	s.path = s.path[:len(s.path)-1]
	g.MarkNode(u, "idle")
	if len(s.path) > 0 {
		g.MarkEdge(s.path[len(s.path)-1], u, "idle")
	}
	return false
}

// find returns the nodes of a path that visits every node once (closing into a cycle if asked),
// or an empty list if there is none.
func (s *search) find() []int {
	// A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
	starts := s.g.Size()
	if s.cycle {
		starts = 1
	}
	for start := 0; start < starts; start++ {
		if s.extend(start) {
			for _, u := range s.path {
				s.g.MarkNode(u, "done")
			}
			s.t.Set("length", len(s.path))
			return s.path
		}
	}
	what := "path"
	if s.cycle {
		what = "cycle"
	}
	s.t.Note("Every start has been tried: there is no Hamiltonian " + what)
	return nil
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	newSearch(t.Graph("g", input.Get("graph")), t, input.Get("cycle").Bool()).find()
}
