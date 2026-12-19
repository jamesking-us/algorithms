// The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from.
package eightpuzzle

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

var goalTiles = [9]int{1, 2, 3, 4, 5, 6, 7, 8, 0} // 0 is the blank
var rowStep = [4]int{-1, 0, 1, 0}                 // the blank moves up, right, down, left
var colStep = [4]int{0, 1, 0, -1}

type puzzle struct {
	board     *algoviz.Grid
	heuristic string
	t         *algoviz.Tracer
	shown     [9]int // the tiles the board on screen holds
}

func newPuzzle(board *algoviz.Grid, heuristic string, t *algoviz.Tracer) *puzzle {
	p := &puzzle{board: board, heuristic: heuristic, t: t}
	for i := 0; i < 9; i++ {
		p.shown[i] = board.Value(i/3, i%3)
	}
	return p
}

// encode writes a board as one number, its tiles read row by row: 123456780 is the goal.
func encode(tiles [9]int) int {
	code := 0
	for _, tile := range tiles {
		code = code*10 + tile
	}
	return code
}

func decode(code int) [9]int {
	var tiles [9]int
	for i := 8; i >= 0; i-- {
		tiles[i] = code % 10
		code /= 10
	}
	return tiles
}

func blankOf(tiles [9]int) int {
	for i := 0; i < 9; i++ {
		if tiles[i] == 0 {
			return i
		}
	}
	return -1
}

// solvable: a slide never changes whether the number of tile pairs out of order is even, and the
// goal has none.
func solvable(tiles [9]int) bool {
	inversions := 0
	for i := 0; i < 9; i++ {
		for j := i + 1; j < 9; j++ {
			if tiles[i] != 0 && tiles[j] != 0 && tiles[i] > tiles[j] {
				inversions++
			}
		}
	}
	return inversions%2 == 0
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// manhattan is how far every tile is from its place, in moves, ignoring that tiles block each other.
func manhattan(tiles [9]int) int {
	total := 0
	for i := 0; i < 9; i++ {
		if tiles[i] != 0 {
			home := tiles[i] - 1
			total += abs(i/3-home/3) + abs(i%3-home%3)
		}
	}
	return total
}

// misplaced is how many tiles are not in their place: each needs at least one move.
func misplaced(tiles [9]int) int {
	count := 0
	for i := 0; i < 9; i++ {
		if tiles[i] != 0 && tiles[i] != goalTiles[i] {
			count++
		}
	}
	return count
}

func (p *puzzle) estimate(tiles [9]int) int {
	if p.heuristic == "manhattan" {
		return manhattan(tiles)
	}
	return misplaced(tiles)
}

// show puts a board on screen, changing only the cells that differ.
func (p *puzzle) show(tiles [9]int) {
	for i := 0; i < 9; i++ {
		if tiles[i] != p.shown[i] {
			if tiles[i] == 0 {
				p.board.Clear(i/3, i%3)
			} else {
				p.board.Set(i/3, i%3, tiles[i])
			}
			p.shown[i] = tiles[i]
		}
	}
}

// search is A*: expand boards in order of moves made so far plus estimated moves still to make.
//
// Both heuristics never overestimate, so the first time the goal is expanded its path is
// as short as possible. Returns the boards from start to goal, as numbers.
func (p *puzzle) search(start [9]int) []int {
	t := p.t
	open := t.PriorityQueue("open")
	moves := map[int]int{} // the fewest moves known to reach each board
	parent := map[int]int{}
	closed := map[int]bool{}
	moves[encode(start)] = 0
	parent[encode(start)] = -1
	open.Push(encode(start), float64(p.estimate(start)))
	expanded := 0
	goal := encode(goalTiles)
	for !open.Empty() {
		code := open.Pop()
		if closed[code] {
			continue // an older entry for a board already expanded by a shorter way
		}
		closed[code] = true
		tiles := decode(code)
		p.show(tiles)
		expanded++
		t.Set("moves made", moves[code])
		t.Set("estimate left", p.estimate(tiles))
		t.Set("expanded", expanded)
		if code == goal {
			break
		}
		blank := blankOf(tiles)
		for k := 0; k < 4; k++ {
			r := blank/3 + rowStep[k]
			c := blank%3 + colStep[k]
			if r < 0 || r > 2 || c < 0 || c > 2 {
				continue
			}
			child := tiles
			child[blank] = child[r*3+c]
			child[r*3+c] = 0
			childCode := encode(child)
			if closed[childCode] {
				continue
			}
			known, ok := moves[childCode]
			if !ok || moves[code]+1 < known {
				moves[childCode] = moves[code] + 1
				parent[childCode] = code
				open.Push(childCode, float64(moves[childCode]+p.estimate(child)))
			}
		}
	}
	path := []int{goal}
	for parent[path[len(path)-1]] != -1 {
		path = append(path, parent[path[len(path)-1]])
	}
	slices.Reverse(path)
	t.Note("Solved in " + strconv.Itoa(len(path)-1) + " moves after expanding " + strconv.Itoa(expanded) +
		" boards. Now the moves from the start")
	return path
}

// replay shows the solution one slide at a time, marking each tile that moves.
func (p *puzzle) replay(path []int) {
	t := p.t
	p.show(decode(path[0]))
	t.Set("estimate left", nil)
	t.Set("expanded", nil)
	landed := -1
	for k := 1; k < len(path); k++ {
		if landed != -1 {
			p.board.Mark(landed/3, landed%3, "idle")
		}
		landed = blankOf(decode(path[k-1])) // the tile slides into where the blank was
		t.Set("moves made", k)
		p.show(decode(path[k]))
		p.board.Mark(landed/3, landed%3, "path")
	}
}

// showDisorder counts, on screen, the pairs of tiles out of order when the board is read row by
// row, marking the tiles that are part of such a pair. Returns the count.
func showDisorder(board *algoviz.Grid, tiles [9]int, t *algoviz.Tracer) int {
	pairs := 0
	t.Set("pairs out of order", pairs)
	var involved [9]bool
	for i := 0; i < 9; i++ {
		if tiles[i] == 0 {
			continue
		}
		board.Mark(i/3, i%3, "active")
		for j := i + 1; j < 9; j++ {
			if tiles[j] != 0 && tiles[i] > tiles[j] {
				pairs++
				t.Set("pairs out of order", pairs)
				involved[i] = true
				involved[j] = true
				board.Mark(j/3, j%3, "rejected")
			}
		}
		if involved[i] {
			board.Mark(i/3, i%3, "rejected")
		} else {
			board.Mark(i/3, i%3, "visited")
		}
	}
	return pairs
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var tiles [9]int
	var rows []string
	i := 0
	for _, row := range input.Get("board").Items() {
		var cells []string
		for _, tile := range row.Items() {
			tiles[i] = tile.Int()
			if tiles[i] != 0 {
				cells = append(cells, strconv.Itoa(tiles[i]))
			} else {
				cells = append(cells, "null")
			}
			i++
		}
		rows = append(rows, "["+strings.Join(cells, ", ")+"]")
	}
	board := t.Grid("board", algoviz.MustParseJSON("{\"values\": ["+strings.Join(rows, ", ")+"]}"))
	if !solvable(tiles) {
		pairs := showDisorder(board, tiles, t)
		counted := strconv.Itoa(pairs) + " pairs of tiles are"
		if pairs == 1 {
			counted = "1 pair of tiles is"
		}
		t.Note(counted + " out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: " +
			"no solution")
		return
	}
	p := newPuzzle(board, input.Get("heuristic").Str(), t)
	path := p.search(tiles)
	p.replay(path)
}
