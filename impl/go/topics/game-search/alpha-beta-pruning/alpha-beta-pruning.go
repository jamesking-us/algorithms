// Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer.
package alphabetapruning

import (
	"strconv"

	"algoviz"
)

const infinity = 1_000_000 // beyond any score in a tree

// position is a position in the game: a leaf with a score, or a choice between moves.
type position struct {
	view  *algoviz.Node // the node on screen; it holds the position's value once that is known
	moves []*position   // the positions one move away, in input order
	best  int           // the move the player whose turn it is should choose
}

type search struct {
	t      *algoviz.Tracer
	leaves int // how many leaf scores have been looked at
}

// build draws the positions described by nested lists depth levels deep, under parent if there is one.
func build(tree algoviz.JSON, depth int, maximizing bool, nodes *algoviz.Nodes, parent *position) *position {
	leaf := depth == 0
	score := 0
	if leaf {
		score = tree.Int()
	}
	p := &position{view: nodes.Create(score), best: -1}
	if parent != nil {
		parent.view.SetChild(strconv.Itoa(len(parent.moves)), p.view)
		parent.moves = append(parent.moves, p)
	}
	if !leaf {
		p.view.Note(turn(maximizing))
		for _, subtree := range tree.Items() {
			build(subtree, depth-1, !maximizing, nodes, p)
		}
	}
	return p
}

func turn(maximizing bool) string {
	if maximizing {
		return "max"
	}
	return "min"
}

func countLeaves(p *position) int {
	if len(p.moves) == 0 {
		return 1
	}
	total := 0
	for _, move := range p.moves {
		total += countLeaves(move)
	}
	return total
}

// bound writes a bound as text. The infinities stand for "no bound yet".
func bound(value int) string {
	if value >= infinity {
		return "+∞"
	}
	if value <= -infinity {
		return "-∞"
	}
	return strconv.Itoa(value)
}

func window(alpha, beta int) string {
	return "α=" + bound(alpha) + " β=" + bound(beta)
}

// prune rules out a position and everything below it: none of it will be looked at.
func prune(p *position) {
	p.view.Mark("rejected")
	for _, move := range p.moves {
		prune(move)
	}
}

// value is the minimax value of a position, exact whenever it lies strictly between alpha and beta.
//
// Alpha is the score Max can already be sure of from the moves tried on the way down, and
// beta the score Min can be sure of. Outside that window only a bound is returned.
func (s *search) value(p *position, maximizing bool, alpha, beta int) int {
	s.t.Enter("alphabeta", "turn", turn(maximizing), "alpha", bound(alpha), "beta", bound(beta))
	p.view.Mark("active")
	if len(p.moves) == 0 {
		score := p.view.Value() // the game ends here, or the look-ahead does: the score is given
		s.leaves++
		s.t.Set("leaves evaluated", s.leaves)
		p.view.Mark("visited")
		s.t.Exit()
		return score
	}

	low := alpha // the window on arrival
	high := beta
	p.view.Note(window(alpha, beta))
	value := infinity
	if maximizing {
		value = -infinity
	}
	for k := range p.moves {
		reply := s.value(p.moves[k], !maximizing, alpha, beta)
		if (maximizing && reply > value) || (!maximizing && reply < value) {
			value = reply
			p.best = k
			p.view.SetValue(value)
		}
		if maximizing && value > alpha {
			alpha = value
			p.view.Note(window(alpha, beta))
		}
		if !maximizing && value < beta {
			beta = value
			p.view.Note(window(alpha, beta))
		}
		if alpha >= beta {
			if k+1 < len(p.moves) {
				other := "Max"
				if maximizing {
					other = "Min"
				}
				s.t.Note("beta " + bound(beta) + " ≤ alpha " + bound(alpha) + ": " + other +
					" already has a choice at least as good higher up and will not let play come here. " +
					"The moves not yet tried are pruned")
				for rest := k + 1; rest < len(p.moves); rest++ {
					prune(p.moves[rest])
				}
			}
			break
		}
	}

	// Inside the window the value is exact; at or beyond an edge it is only a bound.
	switch {
	case value <= low:
		p.view.Note("≤" + strconv.Itoa(value))
	case value >= high:
		p.view.Note("≥" + strconv.Itoa(value))
	default:
		p.view.Note("")
	}
	p.view.Mark("visited")
	s.t.Exit()
	return value
}

// bestLine gives the moves both players choose from the root on, marked as the answer.
func bestLine(root *position) []int {
	var line []int
	p := root
	p.view.Mark("path")
	for len(p.moves) > 0 {
		line = append(line, p.best)
		p = p.moves[p.best]
		p.view.Mark("path")
	}
	return line
}

// solve evaluates a game tree with Max to move at the root. Returns its value, the best line of play and
// how many leaves had to be looked at.
func solve(tree algoviz.JSON, depth int, t *algoviz.Tracer) (int, []int, int) {
	nodes := t.Nodes("tree", "tree")
	root := build(tree, depth, true, nodes, nil)
	s := &search{t: t}
	value := s.value(root, true, -infinity, infinity)
	line := bestLine(root)
	total := countLeaves(root)
	t.Note("Max should play move " + strconv.Itoa(line[0]+1) + " for a score of " + strconv.Itoa(value) +
		". Alpha-beta looked at " + strconv.Itoa(s.leaves) + " of the " + strconv.Itoa(total) +
		" leaves; minimax looks at all " + strconv.Itoa(total) + " and gives the same answer")
	return value, line, s.leaves
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("tree"), input.Get("depth").Int(), t)
}
