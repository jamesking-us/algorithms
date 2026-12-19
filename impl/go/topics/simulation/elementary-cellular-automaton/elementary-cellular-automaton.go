// Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.
//
// A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
// number, written in binary, lists the new state for each pattern: bit k is the new state for the
// pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.
package elementarycellularautomaton

import (
	"strconv"

	"algoviz"
)

var patterns = []string{"111", "110", "101", "100", "011", "010", "001", "000"}

// ruleTable writes the rule out as a table: under each pattern, the state it produces.
func ruleTable(t *algoviz.Tracer, rule int) *algoviz.Grid {
	table := t.Table("rule", []string{"rule " + strconv.Itoa(rule)}, patterns)
	for k := 0; k < 8; k++ {
		table.Set(0, k, (rule>>(7-k))&1)
	}
	return table
}

// showLive makes a cell live: a live cell holds 1 and is coloured; a dead cell is left empty.
func showLive(world *algoviz.Grid, r, c int) {
	world.Set(r, c, 1)
	world.Mark(r, c, "done")
}

// cellAbove is the state of cell c of the previous row, which is row r - 1 of the grid. Off the
// ends: 0, or wrap around.
func cellAbove(world *algoviz.Grid, row []int, r, c int, wrap bool) int {
	cols := len(row)
	if wrap {
		c = (c + cols) % cols
	} else if c < 0 || c >= cols {
		return 0
	}
	world.Get(r-1, c)
	return row[c]
}

// nextRow computes row r of the grid from row r - 1, which is row.
func nextRow(world, table *algoviz.Grid, row []int, r int, wrap bool) []int {
	next := make([]int, len(row))
	for c := 0; c < len(row); c++ {
		left := cellAbove(world, row, r, c-1, wrap)
		centre := cellAbove(world, row, r, c, wrap)
		right := cellAbove(world, row, r, c+1, wrap)
		pattern := 4*left + 2*centre + right
		next[c] = table.Get(0, 7-pattern)
		if next[c] == 1 {
			showLive(world, r, c)
		}
	}
	return next
}

// automaton fills the grid row by row. Rows after the first detailedRows are computed without
// showing each lookup.
func automaton(world, table *algoviz.Grid, t *algoviz.Tracer, first []int, wrap bool, detailedRows int) [][]int {
	rows := [][]int{first}
	for c := 0; c < len(first); c++ {
		if first[c] == 1 {
			showLive(world, 0, c)
		}
	}
	for r := 1; r < world.Rows(); r++ {
		detailed := r <= detailedRows
		if r == detailedRows+1 {
			t.Note("Skipping ahead: each further row is worked out the same way, and only its result is shown.")
		}
		if !detailed {
			t.Pause()
		}
		rows = append(rows, nextRow(world, table, rows[len(rows)-1], r, wrap))
		if !detailed {
			t.Resume()
			for c := 0; c < len(first); c++ {
				if rows[r][c] == 1 {
					showLive(world, r, c)
				}
			}
		}
		t.Set("generation", r)
	}
	return rows
}

// firstRow is the live cells drawn as O in the input's first row or, given a seed, each cell live
// with the given chance.
func firstRow(input algoviz.JSON, cols int) []int {
	first := make([]int, cols)
	if input.Has("seed") {
		prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
		percent := input.Get("percent").Int()
		for c := 0; c < cols; c++ {
			if prng.NextInt(100) < percent {
				first[c] = 1
			}
		}
		return first
	}
	line := input.Get("world").Get("cells").At(0).Str()
	for c := 0; c < cols; c++ {
		if line[c] == 'O' {
			first[c] = 1
		}
	}
	return first
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	world := t.Grid("world", input.Get("world"))
	table := ruleTable(t, input.Get("rule").Int())
	automaton(world, table, t, firstRow(input, world.Cols()), input.Get("wrap").Bool(),
		input.Get("detailed_rows").Int())
}
