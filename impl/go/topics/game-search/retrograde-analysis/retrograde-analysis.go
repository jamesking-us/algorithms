// Retrograde analysis: solve a game graph backwards from the end. A position where the player to
// move has no move is lost. Working back along the moves, a position with a move to a lost position
// is won, and a position whose every move leads to a won position is lost; a counter of the moves
// not yet known to lead to a won position finds those. Positions never labelled are draws: from them
// neither player can force a result, and play can go on for ever.
package retrogradeanalysis

import (
	"strconv"

	"algoviz"
)

// outcome is the outcome of a position for the player to move.
type outcome int

const (
	unknown outcome = iota
	won
	lost
)

// solve returns the outcome of every position of the game graph g, whose edges are the moves.
func solve(g *algoviz.Graph, t *algoviz.Tracer) []outcome {
	n := g.Size()
	predecessors := make([][]int, n) // the positions with a move to each one
	unresolved := make([]int, n)     // moves from each position not yet known to lead to a won position
	for _, edge := range g.Edges() {
		predecessors[edge.V] = append(predecessors[edge.V], edge.U)
		unresolved[edge.U]++
	}
	result := make([]outcome, n)
	resolved := t.Queue("resolved", "game")
	for u := 0; u < n; u++ {
		g.SetValue(u, float64(unresolved[u]))
		if unresolved[u] == 0 { // no move at all: the player to move has lost
			result[u] = lost
			g.MarkNode(u, "rejected")
			resolved.Push(u)
		}
	}
	for !resolved.Empty() {
		v := resolved.Pop()
		for _, u := range predecessors[v] {
			if result[u] != unknown {
				continue
			}
			g.Inspect(u, v)
			if result[v] == lost { // u can move to v and leave the opponent lost
				result[u] = won
				g.MarkNode(u, "done")
				g.MarkEdge(u, v, "path")
				g.ClearValue(u)
				resolved.Push(u)
			} else { // this move hands the opponent a win: one fewer move left to try
				unresolved[u]--
				g.SetValue(u, float64(unresolved[u]))
				if unresolved[u] == 0 {
					result[u] = lost
					g.MarkNode(u, "rejected")
					resolved.Push(u)
				}
			}
		}
	}
	draws := 0
	for u := 0; u < n; u++ {
		if result[u] == unknown {
			g.MarkNode(u, "frontier")
			draws++
		}
	}
	if draws > 0 {
		t.Note(strconv.Itoa(draws) + " positions are never labelled: each keeps a move that avoids losing, so they are draws")
	} else {
		t.Note("Every position is labelled won or lost: this game has no draws")
	}
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Won for the mover")
	t.Legend("rejected", "Lost for the mover")
	t.Legend("frontier", "Draw")
	t.Legend("path", "Winning move")
	solve(t.Graph("game", input.Get("graph")), t)
}
