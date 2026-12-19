// Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.
//
// That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
// the next square in the same order.
package knightstour

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

// moves: the eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order.
var moves = [][2]int{{-2, 1}, {-1, 2}, {1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}}

// candidate is a square the knight could jump to, with the number of onward moves it has.
type candidate struct {
	degree, r, c int
}

// tour searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them.
type tour struct {
	board      *algoviz.Grid
	t          *algoviz.Tracer
	n          int
	visited    [][]bool
	backtracks int
}

func newTour(board *algoviz.Grid, t *algoviz.Tracer) *tour {
	n := board.Rows()
	visited := make([][]bool, n)
	for r := range visited {
		visited[r] = make([]bool, n)
	}
	return &tour{board: board, t: t, n: n, visited: visited}
}

// free: is (r, c) on the board and not visited yet?
func (k *tour) free(r, c int) bool {
	return r >= 0 && r < k.n && c >= 0 && c < k.n && !k.visited[r][c]
}

// onward is how many free squares a knight standing on (r, c) could jump to.
func (k *tour) onward(r, c int) int {
	count := 0
	for _, move := range moves {
		if k.free(r+move[0], c+move[1]) {
			count++
		}
	}
	return count
}

// visit: the knight makes its move-th jump to (r, c). Complete the tour from there, or return false.
func (k *tour) visit(r, c, move int) bool {
	board := k.board
	k.visited[r][c] = true
	board.Set(r, c, move)
	if move == k.n*k.n {
		board.Mark(r, c, "path") // the last square: every square has its number
		return true
	}
	board.Mark(r, c, "active")

	// Warnsdorff's rule: look at every free square in reach and count its onward moves.
	var candidates []candidate // in the order of moves
	for _, step := range moves {
		nr := r + step[0]
		nc := c + step[1]
		if k.free(nr, nc) {
			degree := k.onward(nr, nc)
			board.Set(nr, nc, degree) // shown on the empty square until the choice is made
			candidates = append(candidates, candidate{degree, nr, nc})
		}
	}
	// Fewest onward moves first; the sort is stable, so ties keep the order of moves.
	slices.SortStableFunc(candidates, func(a, b candidate) int { return cmp.Compare(a.degree, b.degree) })
	for _, next := range candidates {
		board.Clear(next.r, next.c)
	}
	if len(candidates) == 0 {
		board.Mark(r, c, "rejected") // a dead end before the board is full
	}

	for _, next := range candidates {
		board.Mark(r, c, "visited")
		if k.visit(next.r, next.c, move+1) {
			return true
		}
		k.backtracks++ // back here: try the next square in the same order
		k.t.Set("backtracks", k.backtracks)
		board.Mark(r, c, "active")
	}

	// Every square in reach led to a dead end: take this jump back.
	k.visited[r][c] = false
	board.Clear(r, c)
	board.Mark(r, c, "idle")
	return false
}

// find looks for a tour of the board starting at (row, col). The board's cells end up holding the move numbers.
func find(board *algoviz.Grid, t *algoviz.Tracer, row, col int) bool {
	found := newTour(board, t).visit(row, col, 1)
	if found {
		board.Mark(row, col, "path")
	} else {
		t.Note("Every order has been tried: there is no tour from this square")
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	n := input.Get("n").Int()
	var rows, cols []string
	for k := 0; k < n; k++ {
		rows = append(rows, strconv.Itoa(n-k))
		cols = append(cols, string(rune('a'+k)))
	}
	board := t.Table("board", rows, cols)
	t.Legend("active", "Knight")
	t.Legend("visited", "Visited")
	t.Legend("rejected", "Dead end")
	t.Legend("path", "First and last square")
	start := input.Get("start")
	find(board, t, start.At(0).Int(), start.At(1).Int())
}
