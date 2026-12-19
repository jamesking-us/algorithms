// The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.
//
// Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
// before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
// of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
// chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
// large fires and grows again.
package forestfiremodel

import (
	"slices"
	"strings"

	"algoviz"
)

const (
	empty   = 0
	tree    = 1
	burning = 2
)

var steps = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}} // above, right, below, left

// burningNeighbour tells whether a neighbour of (r, c) above, right, below or left of it is burning.
func burningNeighbour(cells [][]int, r, c int) bool {
	rows := len(cells)
	cols := len(cells[0])
	for _, step := range steps {
		nr := r + step[0]
		nc := c + step[1]
		if nr >= 0 && nr < rows && nc >= 0 && nc < cols && cells[nr][nc] == burning {
			return true
		}
	}
	return false
}

// nextGeneration computes one generation. cells is the old forest and is only read; returns the new one. The
// random draws are made in reading order: one for every tree with no burning neighbour, one for every empty cell.
func nextGeneration(forest *algoviz.Grid, cells [][]int, grow, lightning float64, prng *algoviz.Prng) [][]int {
	rows := len(cells)
	cols := len(cells[0])
	after := make([][]int, rows)
	for r := 0; r < rows; r++ {
		after[r] = slices.Clone(cells[r])
	}
	for r := 0; r < rows; r++ {
		for c := 0; c < cols; c++ {
			switch cells[r][c] {
			case burning:
				after[r][c] = empty
				forest.Mark(r, c, "idle")
			case tree:
				if burningNeighbour(cells, r, c) {
					after[r][c] = burning
					forest.Mark(r, c, "path")
				} else if prng.NextDouble() < lightning {
					after[r][c] = burning
					forest.Mark(r, c, "frontier")
				}
			default:
				if prng.NextDouble() < grow {
					after[r][c] = tree
					forest.Mark(r, c, "done")
				}
			}
		}
	}
	return after
}

func count(cells [][]int, state int) int {
	total := 0
	for _, row := range cells {
		for _, cell := range row {
			if cell == state {
				total++
			}
		}
	}
	return total
}

// forestFire runs for generations generations, or until nothing burns and nothing can grow or ignite.
func forestFire(forest *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, cells [][]int, grow,
	lightning float64, generations int, prng *algoviz.Prng) [][]int {
	chart.Add("trees", 0, float64(count(cells, tree)))
	chart.Add("burning", 0, float64(count(cells, burning)))
	for generation := 1; generation <= generations; generation++ {
		cells = nextGeneration(forest, cells, grow, lightning, prng)
		t.Set("generation", generation)
		chart.Add("trees", float64(generation), float64(count(cells, tree)))
		chart.Add("burning", float64(generation), float64(count(cells, burning)))
		if count(cells, burning) == 0 && grow == 0 && lightning == 0 {
			t.Note("Nothing is burning and nothing can grow: the fire is out.")
			break
		}
	}
	return cells
}

// startingForest puts trees on density percent of the cells, chosen at random, with fires at the cells listed in fires.
func startingForest(input algoviz.JSON, prng *algoviz.Prng) [][]int {
	rows := input.Get("rows").Int()
	cols := input.Get("cols").Int()
	density := input.Get("density").Int()
	cells := make([][]int, rows)
	for r := 0; r < rows; r++ {
		cells[r] = make([]int, cols)
		for c := 0; c < cols; c++ {
			if prng.NextInt(100) < density {
				cells[r][c] = tree
			} else {
				cells[r][c] = empty
			}
		}
	}
	if input.Has("fires") {
		for _, fire := range input.Get("fires").Items() {
			cells[fire.At(0).Int()][fire.At(1).Int()] = burning
		}
	}
	return cells
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Tree")
	t.Legend("path", "Burning")
	t.Legend("frontier", "Struck by lightning")
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	cells := startingForest(input, prng)
	rows := len(cells)
	cols := len(cells[0])
	row := "\"" + strings.Repeat(".", cols) + "\""
	lines := make([]string, rows)
	for r := range lines {
		lines[r] = row
	}
	forest := t.Grid("forest", algoviz.MustParseJSON("{\"cells\": ["+strings.Join(lines, ", ")+"]}"))
	for r := 0; r < forest.Rows(); r++ {
		for c := 0; c < forest.Cols(); c++ {
			switch cells[r][c] {
			case tree:
				forest.Mark(r, c, "done")
			case burning:
				forest.Mark(r, c, "path")
			}
		}
	}
	chart := t.Plot("counts", []string{"trees", "burning"}, "generation", "cells")
	grow := input.Get("grow").Float()
	lightning := input.Get("lightning").Float()
	t.Set("p (grow)", grow)
	t.Set("f (lightning)", lightning)
	forestFire(forest, chart, t, cells, grow, lightning, input.Get("generations").Int(), prng)
}
