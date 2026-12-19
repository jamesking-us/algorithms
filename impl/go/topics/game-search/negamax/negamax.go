// Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper.
package negamax

import (
	"strconv"

	"algoviz"
)

const infinity = 1_000_000 // beyond any score in a tree

// position is a position in the game. score is from Max's point of view: the final score where the game
// ends, and elsewhere an estimate, used when the search has to stop there.
type position struct {
	view      *algoviz.Node // the node on screen; it holds the position's value for the player to move
	score     int
	maxToMove bool
	moves     []*position // the positions one move away, in input order
	order     []int       // the order in which to try the moves: the best of the last pass first
	best      int         // the move found best by the last search of this position
	touched   bool        // whether the last pass changed the node on screen
}

type search struct {
	t        *algoviz.Tracer
	searched int // positions looked at, over all passes
}

// build draws a position and everything below it. A node shows its value once searched, and 0 until then.
func build(spec algoviz.JSON, maxToMove bool, nodes *algoviz.Nodes, parent *position) *position {
	moves := spec.Get("moves").Items()
	leaf := len(moves) == 0
	score := spec.Get("score").Int()
	shown := 0
	if leaf {
		shown = score
	}
	p := &position{view: nodes.Create(shown), score: score, maxToMove: maxToMove, best: -1}
	if parent != nil {
		parent.view.SetChild(strconv.Itoa(len(parent.moves)), p.view)
		parent.moves = append(parent.moves, p)
	}
	if maxToMove {
		p.view.Note("Max")
	} else {
		p.view.Note("Min")
	}
	for k := range moves {
		build(moves[k], !maxToMove, nodes, p)
		p.order = append(p.order, k)
	}
	return p
}

func bound(value int) string {
	if value >= infinity {
		return "+∞"
	}
	if value <= -infinity {
		return "-∞"
	}
	return strconv.Itoa(value)
}

// value is the value of a position for the player to move, looking depth moves ahead.
//
// Both players maximise their own value, and one player's gain is the other's loss, so a
// move is worth to the mover the negative of what the position after it is worth to the
// opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
func (s *search) value(p *position, depth, alpha, beta int) int {
	s.t.Enter("negamax", "depth", depth, "alpha", bound(alpha), "beta", bound(beta))
	p.view.Mark("active")
	p.touched = true
	s.searched++
	sign := -1
	if p.maxToMove {
		sign = 1
	}
	if len(p.moves) == 0 || depth == 0 {
		value := sign * p.score // the game is over, or the look-ahead is: use the score or the estimate
		p.view.SetValue(value)
		if len(p.moves) == 0 {
			p.view.Mark("visited")
		} else {
			p.view.Mark("frontier")
		}
		s.t.Exit()
		return value
	}

	value := -infinity
	for tried := 0; tried < len(p.order); tried++ {
		k := p.order[tried]
		reply := -s.value(p.moves[k], depth-1, -beta, -alpha)
		if reply > value {
			value = reply
			p.best = k
			p.view.SetValue(value)
		}
		alpha = max(alpha, value)
		if alpha >= beta {
			if tried+1 < len(p.order) {
				s.t.Note(bound(value) + " ≥ beta " + bound(beta) +
					": the opponent will not allow this. The other moves are pruned")
				for rest := tried + 1; rest < len(p.order); rest++ {
					prune(p.moves[p.order[rest]])
				}
			}
			break
		}
	}
	// Next time, try the best move first and the others in the order they had.
	order := []int{p.best}
	for _, k := range p.order {
		if k != p.best {
			order = append(order, k)
		}
	}
	p.order = order
	p.view.Mark("visited")
	s.t.Exit()
	return value
}

// prune rules out a position and everything below it in this pass.
func prune(p *position) {
	p.view.Mark("rejected")
	p.touched = true
	for _, move := range p.moves {
		prune(move)
	}
}

// reset clears what the last pass left on screen.
func reset(p *position) {
	if p.touched {
		p.view.Mark("idle")
		if len(p.moves) > 0 {
			p.view.SetValue(0)
		} else {
			p.view.SetValue(p.score)
		}
		p.touched = false
	}
	for _, move := range p.moves {
		reset(move)
	}
}

// unordered forgets what earlier passes learned about the order of moves.
func unordered(p *position) {
	p.order = nil
	for k := range p.moves {
		p.order = append(p.order, k)
	}
	for _, move := range p.moves {
		unordered(move)
	}
}

// bestLine gives the moves both players choose from the root on, as far as the last pass looked, marked
// as the answer.
func bestLine(root *position, depth int) []int {
	var line []int
	p := root
	p.view.Mark("path")
	for len(p.moves) > 0 && len(line) < depth {
		line = append(line, p.best)
		p = p.moves[p.best]
		p.view.Mark("path")
	}
	return line
}

// iterativeDeepening searches to depth 1, then 2, and so on to maxDepth. Each pass tries first the moves
// the last one found best. Returns the value of the root for Max and the number of positions the last pass
// looked at.
func iterativeDeepening(root *position, maxDepth int, passes *algoviz.Grid, t *algoviz.Tracer) (int, int) {
	s := &search{t: t}
	value := 0
	cost := 0
	for depth := 1; depth <= maxDepth; depth++ {
		if depth > 1 {
			reset(root)
			t.Note("Search again, one move deeper. Every position tries the best move of the last pass first")
		}
		t.Set("depth limit", depth)
		before := s.searched
		value = s.value(root, depth, -infinity, infinity)
		cost = s.searched - before
		passes.Set(depth-1, 0, value)
		passes.Set(depth-1, 1, root.best+1)
		passes.Set(depth-1, 2, cost)
	}
	return value, cost
}

// solve searches a game tree with Max to move at the root. Returns the value, the best line, and the
// positions the deepest pass looked at with and without move ordering.
func solve(tree algoviz.JSON, maxDepth int, t *algoviz.Tracer) (int, []int, int, int) {
	nodes := t.Nodes("tree", "tree")
	root := build(tree, true, nodes, nil)
	var labels []string
	for d := 1; d <= maxDepth; d++ {
		labels = append(labels, "depth "+strconv.Itoa(d))
	}
	passes := t.Table("passes", labels, []string{"value", "move", "positions"})
	value, cost := iterativeDeepening(root, maxDepth, passes, t)
	line := bestLine(root, maxDepth)

	// The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
	t.Pause()
	unordered(root)
	plain := &search{t: t}
	plain.value(root, maxDepth, -infinity, infinity)
	t.Resume()
	t.Note("Max plays move " + strconv.Itoa(line[0]+1) + " for " + strconv.Itoa(value))
	if cost <= plain.searched {
		t.Note("With the best moves of the earlier passes first, the depth " + strconv.Itoa(maxDepth) + " pass looked at " +
			strconv.Itoa(cost) + " positions; with the moves in input order it would have looked at " +
			strconv.Itoa(plain.searched))
	} else {
		t.Note("The depth " + strconv.Itoa(maxDepth) + " pass looked at " + strconv.Itoa(cost) + " positions, more than the " +
			strconv.Itoa(plain.searched) + " it would have needed with the moves in input order: the shallower passes put a bad move first")
	}
	return value, line, cost, plain.searched
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("tree"), input.Get("depth").Int(), t)
}
