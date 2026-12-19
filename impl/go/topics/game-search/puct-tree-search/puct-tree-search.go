// Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
// probability, and the rule that picks which move to look at next weighs that prior against what the search
// has found so far. The priors here are given in the input; in a real system a policy network supplies them.
package pucttreesearch

import (
	"strconv"
	"strings"

	"algoviz"
)

// squareRoot is Newton's method, written out so that every language computes the same digits: start
// above the root and step down until the steps stop getting smaller.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	root := 1.0
	if x > 1.0 {
		root = x
	}
	for {
		closer := 0.5 * (root + x/root)
		if closer >= root {
			return root
		}
		root = closer
	}
}

// twoPlaces writes a number between 0 and 1 to two decimal places.
func twoPlaces(value float64) string {
	hundredths := int(value*100.0 + 0.5)
	return strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths/10%10) + strconv.Itoa(hundredths%10)
}

// line is the best score reachable from a node, and the moves that reach it.
type line struct {
	score float64
	moves []int
}

// puzzle is a puzzle as a tree of moves. Node 0 is the start. Every other node is the position
// after one more move and carries the prior probability of that move; a node with no moves is a
// finished line and carries its score, between 0 and 1.
type puzzle struct {
	parent []int
	name   []string
	prior  []float64
	score  []float64
	moves  [][]int
}

func newPuzzle(nodes algoviz.JSON) *puzzle {
	count := nodes.Len()
	p := &puzzle{parent: make([]int, count), name: make([]string, count), prior: make([]float64, count),
		score: make([]float64, count), moves: make([][]int, count)}
	for node := 0; node < count; node++ {
		given := nodes.At(node)
		p.parent[node] = given.Get("parent").Int()
		p.name[node] = given.Get("move").Str()
		p.prior[node] = given.Get("prior").Float()
		p.score[node] = given.Get("score").Float()
	}
	for node := 1; node < count; node++ {
		p.moves[p.parent[node]] = append(p.moves[p.parent[node]], node)
	}
	return p
}

// bestLine returns the best score reachable from a node and the moves that reach it, by trying
// every line.
func (p *puzzle) bestLine(node int) line {
	if len(p.moves[node]) == 0 {
		return line{p.score[node], nil}
	}
	bestScore := -1.0
	var best []int
	for _, move := range p.moves[node] {
		l := p.bestLine(move)
		if l.score > bestScore {
			bestScore = l.score
			best = append([]int{move}, l.moves...)
		}
	}
	return line{bestScore, best}
}

// puctSearch is the search tree: for every position reached so far, how often it was visited and
// what the simulations through it scored in total.
type puctSearch struct {
	puzzle      *puzzle
	exploration float64
	prng        *algoviz.Prng
	t           *algoviz.Tracer
	visits      []int
	total       []float64
	expanded    []bool
	changed     []bool // visited since its note was last written
	tree        *algoviz.Nodes
	view        []*algoviz.Node
}

func newPuctSearch(p *puzzle, exploration float64, prng *algoviz.Prng, t *algoviz.Tracer) *puctSearch {
	count := len(p.parent)
	s := &puctSearch{puzzle: p, exploration: exploration, prng: prng, t: t,
		visits: make([]int, count), total: make([]float64, count), expanded: make([]bool, count),
		changed: make([]bool, count)}
	s.tree = t.Nodes("tree", "tree")
	s.view = make([]*algoviz.Node, count)
	s.view[0] = s.tree.Create(0, "start")
	return s
}

// mean is the average score of the simulations through a node; 0 for a node not visited yet.
func (s *puctSearch) mean(node int) float64 {
	if s.visits[node] > 0 {
		return s.total[node] / float64(s.visits[node])
	}
	return 0.0
}

// puct is what the search knows about a move plus what it is still owed: the mean so far, and a
// bonus that is proportional to the prior and shrinks each time the move is visited.
func (s *puctSearch) puct(node int) float64 {
	parent := s.puzzle.parent[node]
	bonus := s.puzzle.prior[node] * squareRoot(float64(s.visits[parent])) / float64(1+s.visits[node])
	return s.mean(node) + s.exploration*bonus
}

// selectPath walks down from the start by the highest PUCT score until a position not expanded
// yet, or a finished line. Returns the positions passed through.
func (s *puctSearch) selectPath() []int {
	p, t := s.puzzle, s.t
	node := 0
	path := []int{0}
	for s.expanded[node] && len(p.moves[node]) > 0 {
		moves := p.moves[node]
		best := moves[0]
		bestScore := 0.0
		for _, move := range moves {
			score := s.puct(move)
			t.Set("PUCT of "+p.name[move], float64(int(score*100.0+0.5))/100.0)
			if move == moves[0] || score > bestScore {
				best = move
				bestScore = score
			}
		}
		for _, move := range moves {
			t.Set("PUCT of "+p.name[move], nil)
		}
		node = best
		s.view[node].Mark("active")
		path = append(path, node)
	}
	return path
}

// expand adds a child for every move from the position, each labelled with its prior.
func (s *puctSearch) expand(node int) {
	p := s.puzzle
	for k, move := range p.moves[node] {
		label := p.name[move] + " " + strconv.Itoa(int(p.prior[move]*100.0+0.5)) + "%"
		s.view[move] = s.tree.Create(0, label)
		s.view[node].SetChild(strconv.Itoa(k), s.view[move])
	}
	s.expanded[node] = true
}

// playout finishes the line from a position with random moves and returns its score.
func (s *puctSearch) playout(node int) float64 {
	p, t := s.puzzle, s.t
	if len(p.moves[node]) == 0 {
		t.Note(p.name[node] + " is a finished line: it scores " + twoPlaces(p.score[node]))
		return p.score[node]
	}
	story := "A random playout from " + p.name[node] + ":"
	for len(p.moves[node]) > 0 {
		moves := p.moves[node]
		node = moves[s.prng.NextInt(len(moves))]
		story += " " + p.name[node]
	}
	t.Note(story + ", which scores " + twoPlaces(p.score[node]))
	return p.score[node]
}

// backUp counts the simulation, and adds its score, in every position on the way down.
func (s *puctSearch) backUp(path []int, value float64) {
	for _, node := range path {
		s.visits[node]++
		s.total[node] += value
		s.changed[node] = true
	}
}

// writeNotes writes visits and mean score beside every node that has been visited since the last
// time. A finished line scores the same every time, so only its visits are written.
func (s *puctSearch) writeNotes() {
	for node := range s.visits {
		if s.changed[node] {
			s.changed[node] = false
			if len(s.puzzle.moves[node]) > 0 {
				s.view[node].Note(strconv.Itoa(s.visits[node]) + "x " + twoPlaces(s.mean(node)))
			} else {
				s.view[node].Note(strconv.Itoa(s.visits[node]) + "x")
			}
		}
	}
}

// search runs the simulations and returns the first move visited most. The first `shown` are
// recorded in full; after that only new nodes are, and the counts are brought up to date every
// reportEvery.
func (s *puctSearch) search(simulations, shown, reportEvery int) int {
	p, t := s.puzzle, s.t
	for simulation := 1; simulation <= simulations; simulation++ {
		reported := simulation <= shown || simulation%reportEvery == 0 || simulation == simulations
		if reported {
			t.Set("simulation", simulation)
		}
		if simulation > shown {
			t.Pause()
		}
		path := s.selectPath()
		leaf := path[len(path)-1]
		t.Resume() // a node must never be added unseen
		if len(p.moves[leaf]) > 0 && !s.expanded[leaf] {
			s.expand(leaf)
		}
		if simulation > shown {
			t.Pause()
		}
		value := s.playout(leaf)
		t.Resume()
		s.backUp(path, value)
		if simulation <= shown {
			for _, node := range path {
				if node != 0 {
					s.view[node].Mark("idle")
				}
			}
		}
		if reported {
			s.writeNotes()
		}
		if simulation == shown && simulation < simulations {
			t.Note("Later simulations repeat these steps. From here on only new nodes are shown as they " +
				"appear, and the counts are brought up to date every " + strconv.Itoa(reportEvery) + " simulations")
		}
	}
	first := p.moves[0]
	chosen := first[0]
	for _, move := range first {
		if s.visits[move] > s.visits[chosen] {
			chosen = move
		}
	}
	return chosen
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "The path of this simulation")
	t.Legend("path", "Chosen move")
	t.Legend("target", "Best line")
	p := newPuzzle(input.Get("nodes"))
	s := newPuctSearch(p, input.Get("exploration").Float(), algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	simulations := input.Get("simulations").Int()
	chosen := s.search(simulations, input.Get("shown").Int(), input.Get("report_every").Int())
	s.view[chosen].Mark("path")
	best := p.bestLine(0)
	var names []string
	for _, node := range best.moves {
		if s.view[node] != nil && node != chosen {
			s.view[node].Mark("target")
		}
		names = append(names, p.name[node])
	}
	verdict := "The search chose a different first move"
	if best.moves[0] == chosen {
		verdict = "The search found its first move"
	}
	t.Note("The search chooses " + p.name[chosen] + ", visited " + strconv.Itoa(s.visits[chosen]) + " times in " +
		strconv.Itoa(simulations) + " simulations. Trying every line shows the best is " + strings.Join(names, " ") +
		", which scores " + twoPlaces(best.score) + ". " + verdict)
}
