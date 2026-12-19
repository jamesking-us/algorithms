// Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.
//
// Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.
package wordsearch

import (
	"strconv"

	"algoviz"
)

// steps are up, right, down, left: the order every grid in this project uses.
var steps = [4][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}}

type wordSearch struct {
	rows   []*algoviz.Text // rows[r] is row r of the grid, one letter per cell
	word   *algoviz.Text
	t      *algoviz.Tracer
	onPath [][]bool
	path   [][2]int
}

func newWordSearch(rows []*algoviz.Text, word *algoviz.Text, t *algoviz.Tracer) *wordSearch {
	onPath := make([][]bool, len(rows))
	for r := range onPath {
		onPath[r] = make([]bool, rows[0].Len())
	}
	return &wordSearch{rows: rows, word: word, t: t, onPath: onPath}
}

// find tries every cell as the start. It returns the cells of the first path that spells the word,
// or an empty list.
func (w *wordSearch) find() [][2]int {
	for r := 0; r < len(w.rows); r++ {
		for c := 0; c < w.rows[r].Len(); c++ {
			if w.search(r, c, 0) {
				return w.path
			}
		}
	}
	return nil
}

// search tells whether the path can go on from cell (r, c) and spell the word from letter i on.
func (w *wordSearch) search(r, c, i int) bool {
	if !w.rows[r].Equal(c, w.word, i) {
		return false
	}
	w.t.Enter("search", "row", r, "col", c, "i", i)
	w.onPath[r][c] = true // mark: this cell is in use
	w.path = append(w.path, [2]int{r, c})
	w.rows[r].Mark(c, "path")
	w.word.Mark(i, "path")
	if i+1 == w.word.Len() {
		w.t.Exit()
		return true
	}
	for _, step := range steps {
		nr := r + step[0]
		nc := c + step[1]
		if nr >= 0 && nr < len(w.rows) && nc >= 0 && nc < w.rows[nr].Len() && !w.onPath[nr][nc] {
			if w.search(nr, nc, i+1) {
				w.t.Exit()
				return true
			}
		}
	}
	w.onPath[r][c] = false // unmark: a different path may use this cell
	w.path = w.path[:len(w.path)-1]
	w.rows[r].Mark(c, "idle")
	w.word.Mark(i, "idle")
	w.t.Exit()
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "On the path")
	grid := input.Get("grid")
	var rows []*algoviz.Text
	for r := 0; r < grid.Len(); r++ {
		rows = append(rows, t.Text("row "+strconv.Itoa(r), grid.At(r).Str()))
	}
	for r := 1; r < len(rows); r++ {
		rows[r].Align(rows[0], 0) // draw the rows one under another, as a grid
	}
	text := input.Get("word").Str()
	word := t.Text("word", text)
	if len(newWordSearch(rows, word, t).find()) == 0 {
		t.Note("No path of neighbouring cells spells " + text)
	}
}
