// Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games.
package montecarlotreesearch

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

var players = []string{"A", "B"} // A moves first

// position is a node of the search tree: a pile of stones, and how the games played through it went.
type position struct {
	view     *algoviz.Node
	stones   int
	mover    int // who made the move that led here: 0 for A, 1 for B
	parent   *position
	children []*position // children[k] is the position after taking k + 1 stones
	visits   int         // the games that passed through this position
	wins     int         // those of them that mover won
}

// search looks for the best first move in Nim: take 1 to maxTake stones, whoever takes the last one wins.
type search struct {
	maxTake     int
	exploration float64
	prng        *algoviz.Prng
	t           *algoviz.Tracer
	tree        *algoviz.Nodes
	root        *position
}

func newSearch(stones, maxTake int, exploration float64, prng *algoviz.Prng, t *algoviz.Tracer) *search {
	s := &search{maxTake: maxTake, exploration: exploration, prng: prng, t: t}
	s.tree = t.Nodes("tree", "tree")
	s.root = &position{view: s.tree.Create(stones), stones: stones, mover: 1} // as if B had just moved: A is to move
	s.root.view.Note("0/0")
	return s
}

// squareRoot is Newton's method for a fixed number of steps: only + - * and /, so every language gets the
// same digits.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	root := 1.0
	if x > 1.0 {
		root = x
	}
	for step := 0; step < 24; step++ {
		root = 0.5 * (root + x/root)
	}
	return root
}

// score is UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little.
func (s *search) score(child *position) float64 {
	won := float64(child.wins) / float64(child.visits)
	bonus := squareRoot(fmath.Log(float64(child.parent.visits)) / float64(child.visits))
	return won + s.exploration*bonus
}

// selectLeaf walks down from the root by the best score until a position that still has a move to try,
// or the end.
func (s *search) selectLeaf() *position {
	p := s.root
	stones := p.view.Value()
	for stones > 0 && len(p.children) == min(s.maxTake, stones) {
		moves := len(p.children)
		best := p.children[0]
		bestScore := 0.0
		for take := 1; take <= moves; take++ {
			child := p.children[take-1]
			childScore := s.score(child)
			s.t.Set("score of taking "+strconv.Itoa(take), childScore)
			if take == 1 || childScore > bestScore {
				best = child
				bestScore = childScore
			}
		}
		p = best
		stones = p.view.Value()
		for take := 1; take <= moves; take++ {
			s.t.Set("score of taking "+strconv.Itoa(take), nil)
		}
	}
	return p
}

// expand adds the position after the first move not tried yet.
func (s *search) expand(p *position) *position {
	take := len(p.children) + 1
	stones := p.stones - take
	child := &position{view: s.tree.Create(stones), stones: stones, mover: 1 - p.mover, parent: p}
	p.children = append(p.children, child)
	p.view.SetChild(strconv.Itoa(take), child.view)
	return child
}

// playout finishes the game from a position with random moves. Returns the winner: 0 for A, 1 for B.
func (s *search) playout(p *position) int {
	stones := p.stones
	player := p.mover
	if stones == 0 {
		s.t.Note("The game is over here: " + players[player] + " took the last stone and wins")
		return player
	}
	var story strings.Builder
	story.WriteString("A random game from here (" + strconv.Itoa(stones) + " left):")
	for stones > 0 {
		player = 1 - player
		take := 1 + s.prng.NextInt(min(s.maxTake, stones))
		stones -= take
		story.WriteString(" " + players[player] + " takes " + strconv.Itoa(take))
		if stones > 0 {
			story.WriteString(",")
		} else {
			story.WriteString(" and wins")
		}
	}
	s.t.Note(story.String())
	return player
}

// backUp counts the game in every position from the new one back up to the root.
func backUp(p *position, winner int) {
	for p != nil {
		p.visits++
		if p.mover == winner {
			p.wins++
		}
		p.view.Note(strconv.Itoa(p.wins) + "/" + strconv.Itoa(p.visits))
		p = p.parent
	}
}

// run runs the four steps iterations times. Returns how many stones the most visited first move takes.
//
// The first shown iterations are recorded in full. After that the walk down the tree and
// the random game are not recorded, only the new node and the counts that change.
func (s *search) run(iterations, shown int) int {
	for iteration := 1; iteration <= iterations; iteration++ {
		s.t.Set("iteration", iteration)
		if iteration > shown {
			s.t.Pause()
		}
		leaf := s.selectLeaf()
		s.t.Resume() // a node must never be added unseen
		if leaf.stones > 0 {
			leaf = s.expand(leaf)
		}
		if iteration > shown {
			s.t.Pause()
		}
		winner := s.playout(leaf)
		s.t.Resume()
		backUp(leaf, winner)
		if iteration == shown && iteration < iterations {
			s.t.Note("Later iterations repeat these four steps. " +
				"From here on only the new node and the counts that change are shown")
		}
	}

	best := s.root.children[0]
	for _, child := range s.root.children {
		if child.visits > best.visits {
			best = child
		}
	}
	take := s.root.stones - best.stones
	s.root.view.Mark("path")
	best.view.Mark("path")
	s.t.Note("The search chooses to take " + strconv.Itoa(take) + ": " + strconv.Itoa(best.visits) + " of the " +
		strconv.Itoa(iterations) + " games started with that move, and A won " + strconv.Itoa(best.wins) + " of them")
	return take
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	s := newSearch(input.Get("stones").Int(), input.Get("max_take").Int(), input.Get("exploration").Float(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	s.run(input.Get("iterations").Int(), input.Get("shown").Int())
}
