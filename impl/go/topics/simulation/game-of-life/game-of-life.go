// Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.
//
// A live cell with two or three live neighbours survives; a dead cell with exactly three comes
// alive; every other cell is dead in the next generation. Each generation is computed from a copy
// of the one before, so no cell sees a neighbour that has already changed.
package gameoflife

import (
	"slices"

	"algoviz"
)

var offsets = [][2]int{{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}}

// liveNeighbours counts how many of the eight cells around (r, c) are alive. With wrap the board is
// a torus.
func liveNeighbours(alive [][]bool, r, c int, wrap bool) int {
	rows := len(alive)
	cols := len(alive[0])
	count := 0
	for _, offset := range offsets {
		nr := r + offset[0]
		nc := c + offset[1]
		if wrap {
			nr = (nr + rows) % rows
			nc = (nc + cols) % cols
		} else if nr < 0 || nr >= rows || nc < 0 || nc >= cols {
			continue // off the edge of a bounded board: always dead
		}
		if alive[nr][nc] {
			count++
		}
	}
	return count
}

// step runs one generation. It returns the new board; alive is the old one and is only read.
func step(board *algoviz.Grid, alive [][]bool, wrap bool) [][]bool {
	rows := len(alive)
	cols := len(alive[0])
	after := make([][]bool, rows)
	for r := 0; r < rows; r++ {
		after[r] = make([]bool, cols)
		for c := 0; c < cols; c++ {
			n := liveNeighbours(alive, r, c, wrap)
			after[r][c] = n == 3 || (alive[r][c] && n == 2)
			if after[r][c] && !alive[r][c] {
				board.Mark(r, c, "frontier") // will be born
			} else if alive[r][c] && !after[r][c] {
				board.Mark(r, c, "rejected") // will die
			}
		}
	}
	// Only now, with every decision taken, does the board change.
	for r := 0; r < rows; r++ {
		for c := 0; c < cols; c++ {
			if after[r][c] && !alive[r][c] {
				board.Mark(r, c, "done")
			} else if alive[r][c] && !after[r][c] {
				board.Mark(r, c, "idle")
			}
		}
	}
	return after
}

func population(alive [][]bool) int {
	count := 0
	for _, row := range alive {
		for _, live := range row {
			if live {
				count++
			}
		}
	}
	return count
}

func same(a, b [][]bool) bool {
	return slices.EqualFunc(a, b, func(x, y []bool) bool { return slices.Equal(x, y) })
}

// gameOfLife runs until generations have passed or the board stops changing. It returns the
// generation reached.
func gameOfLife(board *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, alive [][]bool, wrap bool, generations int) int {
	for r := 0; r < board.Rows(); r++ {
		for c := 0; c < board.Cols(); c++ {
			if alive[r][c] {
				board.Mark(r, c, "done")
			}
		}
	}
	generation := 0
	t.Set("generation", generation)
	t.Set("population", population(alive))
	chart.Add("population", float64(generation), float64(population(alive)))
	for generation < generations {
		after := step(board, alive, wrap)
		generation++
		t.Set("generation", generation)
		t.Set("population", population(after))
		chart.Add("population", float64(generation), float64(population(after)))
		if same(after, alive) {
			t.Note("Nothing changed: the board has settled into a still life.")
			return generation
		}
		alive = after
	}
	return generation
}

// startingBoard returns the cells drawn as O in the input, or, given a seed, a random soup in which
// each cell is alive with the given chance.
func startingBoard(input algoviz.JSON, rows, cols int) [][]bool {
	alive := make([][]bool, rows)
	for r := range alive {
		alive[r] = make([]bool, cols)
	}
	if input.Has("seed") {
		prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
		percent := input.Get("percent").Int()
		for r := 0; r < rows; r++ {
			for c := 0; c < cols; c++ {
				alive[r][c] = prng.NextInt(100) < percent
			}
		}
		return alive
	}
	cells := input.Get("board").Get("cells").Items()
	for r := 0; r < rows; r++ {
		line := cells[r].Str()
		for c := 0; c < cols; c++ {
			alive[r][c] = line[c] == 'O'
		}
	}
	return alive
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Alive")
	t.Legend("frontier", "Being born")
	t.Legend("rejected", "Dying")
	board := t.Grid("board", input.Get("board"))
	chart := t.Plot("population", []string{"population"}, "generation", "cells alive")
	alive := startingBoard(input, board.Rows(), board.Cols())
	gameOfLife(board, chart, t, alive, input.Get("wrap").Bool(), input.Get("generations").Int())
}
