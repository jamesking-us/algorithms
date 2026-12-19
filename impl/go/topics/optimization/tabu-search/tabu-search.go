// Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move.
package tabusearch

import (
	"slices"

	"algoviz"
)

var sides = []string{"visited", "target"} // how each side of the cut is coloured

// The table's columns.
const (
	gainCol = 0
	tabuCol = 1
)

type search struct {
	graph     *algoviz.Graph
	moves     *algoviz.Grid // one row per node: what moving it would gain, and until when it may not move
	chart     *algoviz.Plot
	t         *algoviz.Tracer
	tabuUntil []int // node v may not move again before iteration tabuUntil[v] + 1
	side      []int
	cut       int
	best      int
	bestSide  []int
}

func newSearch(graph *algoviz.Graph, moves *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, side []int) *search {
	s := &search{graph: graph, moves: moves, chart: chart, t: t, side: slices.Clone(side)}
	s.tabuUntil = make([]int, graph.Size())
	s.cut = cutWeight(graph, s.side)
	s.best = s.cut
	s.bestSide = slices.Clone(s.side)
	return s
}

// cutWeight is the total weight of the edges whose ends are on different sides.
func cutWeight(graph *algoviz.Graph, side []int) int {
	total := 0
	for _, e := range graph.Edges() {
		if side[e.U] != side[e.V] {
			total += int(e.Weight)
		}
	}
	return total
}

// gainOf says how much the cut would grow if v changed sides: its uncut edges join the cut and its cut
// edges leave.
func gainOf(graph *algoviz.Graph, side []int, v int) int {
	gain := 0
	for _, e := range graph.Edges() {
		if e.U == v || e.V == v {
			other := e.U
			if e.U == v {
				other = e.V
			}
			w := int(e.Weight)
			if side[other] == side[v] {
				gain += w
			} else {
				gain += -w
			}
		}
	}
	return gain
}

// choose picks the move with the largest gain that is not tabu, or that is tabu but would beat the best
// cut so far.
func (s *search) choose(iteration int) int {
	chosen := -1
	chosenGain := 0
	for v := 0; v < s.graph.Size(); v++ {
		gain := s.moves.Get(v, gainCol)
		tabu := iteration <= s.tabuUntil[v]
		// Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
		allowed := !tabu || s.cut+gain > s.best
		if allowed && (chosen < 0 || gain > chosenGain) {
			chosen = v
			chosenGain = gain
		}
	}
	return chosen
}

// flip moves v to the other side, updates the gains it changes and makes moving it back tabu.
func (s *search) flip(v, iteration, tenure int) {
	s.cut += s.moves.Value(v, gainCol)
	s.side[v] = 1 - s.side[v]
	s.graph.MarkNode(v, sides[s.side[v]])
	s.moves.Set(v, gainCol, -s.moves.Value(v, gainCol))
	for u := range s.graph.Neighbors(v) {
		w := int(s.graph.Weight(v, u))
		// The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
		if s.side[u] == s.side[v] {
			s.graph.MarkEdge(v, u, "idle")
			s.moves.Set(u, gainCol, s.moves.Value(u, gainCol)+2*w)
		} else {
			s.graph.MarkEdge(v, u, "done")
			s.moves.Set(u, gainCol, s.moves.Value(u, gainCol)-2*w)
		}
	}
	if tenure > 0 {
		s.tabuUntil[v] = iteration + tenure
		s.moves.Set(v, tabuCol, s.tabuUntil[v])
		s.moves.Mark(v, tabuCol, "rejected")
	}
}

// run makes iterations moves and returns the sides of the best cut seen.
func (s *search) run(iterations, tenure int) []int {
	s.chart.Add("cut", 0, float64(s.cut))
	s.chart.Add("best", 0, float64(s.best))
	for iteration := 1; iteration <= iterations; iteration++ {
		s.t.Set("iteration", iteration)
		v := s.choose(iteration)
		if v < 0 {
			s.t.Note("Every node is tabu: no move is allowed this time")
		} else {
			if iteration <= s.tabuUntil[v] {
				s.t.Note("Moving " + s.graph.Label(v) + " is tabu, but it beats the best cut so far: aspiration allows it")
			} else if s.moves.Value(v, gainCol) < 0 {
				s.t.Note("No move improves the cut. Take the least bad one: move " + s.graph.Label(v))
			}
			s.flip(v, iteration, tenure)
			s.t.Set("cut", s.cut)
		}
		// Moves made tenure iterations ago stop being tabu.
		for u := 0; u < s.graph.Size(); u++ {
			if s.tabuUntil[u] == iteration {
				s.moves.Clear(u, tabuCol)
				s.moves.Mark(u, tabuCol, "idle")
			}
		}
		if s.cut > s.best {
			s.best = s.cut
			s.bestSide = slices.Clone(s.side)
			s.t.Set("best", s.best)
		}
		s.chart.Add("cut", float64(iteration), float64(s.cut))
		s.chart.Add("best", float64(iteration), float64(s.best))
	}
	return s.bestSide
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	graph := t.Graph("graph", input.Get("graph"))
	t.Legend("visited", "Side 1")
	t.Legend("target", "Side 2")
	t.Legend("done", "In the cut")
	t.Legend("rejected", "Tabu")
	n := graph.Size()
	side := input.Get("start").Ints()
	for v := 0; v < n; v++ {
		graph.MarkNode(v, sides[side[v]])
	}
	for _, e := range graph.Edges() {
		if side[e.U] != side[e.V] {
			graph.MarkEdge(e.U, e.V, "done")
		}
	}
	var labels []string
	for v := 0; v < n; v++ {
		labels = append(labels, graph.Label(v))
	}
	moves := t.Table("moves", labels, []string{"gain", "tabu until"})
	for v := 0; v < n; v++ {
		moves.Set(v, gainCol, gainOf(graph, side, v))
	}
	chart := t.Plot("cut weight", []string{"cut", "best"}, "iteration", "weight")
	s := newSearch(graph, moves, chart, t, side)
	t.Set("cut", s.cut)
	t.Set("best", s.best)
	bestSide := s.run(input.Get("iterations").Int(), input.Get("tenure").Int())

	if s.cut < s.best {
		t.Note("Return to the best cut seen")
		for v := 0; v < n; v++ {
			if bestSide[v] != s.side[v] {
				graph.MarkNode(v, sides[bestSide[v]])
			}
		}
		for _, e := range graph.Edges() {
			wasCut := bestSide[e.U] != bestSide[e.V]
			if wasCut != (s.side[e.U] != s.side[e.V]) {
				state := "idle"
				if wasCut {
					state = "done"
				}
				graph.MarkEdge(e.U, e.V, state)
			}
		}
	}
	t.Set("cut", s.best)
}
