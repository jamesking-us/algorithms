// Bridges and articulation points: one depth-first search finds every edge and node the graph
// cannot lose.
package bridgesandarticulationpoints

import (
	"strconv"

	"algoviz"
)

const discRow, lowRow = 0, 1 // the two rows of the table

// search is a depth-first search that numbers nodes as it discovers them and tracks how high each
// subtree can climb.
type search struct {
	g       *algoviz.Graph
	t       *algoviz.Tracer
	times   *algoviz.Grid
	disc    []int // when each node was discovered, counting from 1; 0: not yet
	low     []int // the earliest node its subtree reaches with at most one edge that leaves the tree
	clock   int
	bridges [][2]int // {parent, child}, in the order they are proved
	isCut   []bool
}

func newSearch(g *algoviz.Graph, t *algoviz.Tracer) *search {
	var labels []string
	for u := 0; u < g.Size(); u++ {
		labels = append(labels, g.Label(u))
	}
	return &search{
		g:     g,
		t:     t,
		times: t.Table("times", []string{"disc", "low"}, labels),
		disc:  make([]int, g.Size()),
		low:   make([]int, g.Size()),
		isCut: make([]bool, g.Size()),
	}
}

// find runs the search from every node not reached yet, so that every piece of the graph is
// covered.
func (s *search) find() {
	s.t.Set("bridges", 0)
	s.t.Set("cut vertices", 0)
	for start := 0; start < s.g.Size(); start++ {
		if s.disc[start] == 0 {
			s.visit(start, -1)
		}
	}
}

func (s *search) setLow(u, time int) {
	s.low[u] = time
	s.times.Set(lowRow, u, time)
	s.g.SetValue(u, float64(time))
}

// visit explores everything reachable from u that is not discovered yet. parent is -1 at a root.
func (s *search) visit(u, parent int) {
	g := s.g
	s.t.Enter("visit", "node", g.Label(u))
	s.clock++
	s.disc[u] = s.clock
	s.times.Set(discRow, u, s.clock)
	s.setLow(u, s.clock)
	g.MarkNode(u, "active")
	children := 0
	for v := range g.Neighbors(u) {
		if v == parent {
			continue // the edge we came down
		}
		if s.disc[v] == 0 {
			children++
			if parent == -1 && children == 2 {
				s.foundRootCut(u)
			}
			g.MarkEdge(u, v, "tree")
			s.visit(v, u)
			if s.low[v] < s.low[u] {
				s.setLow(u, s.low[v]) // whatever v's subtree reaches, u's subtree reaches too
			}
			if s.low[v] > s.disc[u] {
				s.foundBridge(u, v)
			}
			if parent != -1 && s.low[v] >= s.disc[u] && !s.isCut[u] {
				s.foundCut(u, v)
			}
		} else if s.disc[v] < s.disc[u] {
			g.MarkEdge(u, v, "rejected") // an edge back up to an ancestor: it closes a cycle
			if s.disc[v] < s.low[u] {
				s.setLow(u, s.disc[v])
			}
		}
	}
	if !s.isCut[u] {
		g.MarkNode(u, "visited")
	}
	s.t.Exit()
}

func (s *search) foundBridge(u, v int) {
	g := s.g
	s.t.Note("low[" + g.Label(v) + "] = " + strconv.Itoa(s.low[v]) + " > disc[" + g.Label(u) + "] = " +
		strconv.Itoa(s.disc[u]) + ": nothing under " + g.Label(v) + " reaches " + g.Label(u) + " or higher, so " +
		g.Label(u) + " – " + g.Label(v) + " is a bridge")
	s.bridges = append(s.bridges, [2]int{u, v})
	g.MarkEdge(u, v, "target")
	s.t.Set("bridges", len(s.bridges))
}

func (s *search) foundCut(u, v int) {
	g := s.g
	s.t.Note("low[" + g.Label(v) + "] = " + strconv.Itoa(s.low[v]) + " ≥ disc[" + g.Label(u) + "] = " +
		strconv.Itoa(s.disc[u]) + ": everything under " + g.Label(v) + " hangs on " + g.Label(u) + ", so " +
		g.Label(u) + " is a cut vertex")
	s.markCut(u)
}

func (s *search) foundRootCut(u int) {
	g := s.g
	s.t.Note(g.Label(u) + " is where the search began and it has a second subtree: only " + g.Label(u) +
		" joins the two, so it is a cut vertex")
	s.markCut(u)
}

func (s *search) markCut(u int) {
	s.isCut[u] = true
	s.g.MarkNode(u, "target")
	count := 0
	for _, cut := range s.isCut {
		if cut {
			count++
		}
	}
	s.t.Set("cut vertices", count)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	newSearch(t.Graph("g", input.Get("graph")), t).find()
}
