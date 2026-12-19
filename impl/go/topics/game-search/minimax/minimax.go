// Minimax: the value of a game tree when one player maximises the score and the other minimises it.
package minimax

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
		if maximizing {
			p.view.Note("max")
		} else {
			p.view.Note("min")
		}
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

// value is the score the game ends with from here if both players always choose their best move.
func (s *search) value(p *position, maximizing bool) int {
	s.t.Enter("minimax", "turn", turn(maximizing))
	p.view.Mark("active")
	var value int
	if len(p.moves) == 0 {
		value = p.view.Value() // the game ends here, or the look-ahead does: the score is given
		s.leaves++
		s.t.Set("leaves evaluated", s.leaves)
	} else {
		value = infinity
		if maximizing {
			value = -infinity
		}
		for k := range p.moves {
			reply := s.value(p.moves[k], !maximizing)
			if (maximizing && reply > value) || (!maximizing && reply < value) {
				value = reply
				p.best = k
			}
		}
		p.view.SetValue(value)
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

// solve evaluates a game tree with Max to move at the root. Returns its value and the best line of play.
func solve(tree algoviz.JSON, depth int, t *algoviz.Tracer) (int, []int) {
	nodes := t.Nodes("tree", "tree")
	root := build(tree, depth, true, nodes, nil)
	value := (&search{t: t}).value(root, true)
	line := bestLine(root)
	t.Note("Max should play move " + strconv.Itoa(line[0]+1) + ": with best play on both sides the game ends at " +
		strconv.Itoa(value))
	return value, line
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("tree"), input.Get("depth").Int(), t)
}
