// Sudoku solver: fill the empty cells one at a time, backtracking when a cell has no digit left.
package sudokusolver

import "algoviz"

// solvePuzzle fills every empty cell (value 0) of a 4x4 or 9x9 puzzle in place. Returns false if
// it has no solution.
func solvePuzzle(grid *algoviz.Grid, t *algoviz.Tracer) bool {
	for cell := 0; cell < grid.Size(); cell++ {
		if grid.Value(grid.Row(cell), grid.Col(cell)) != 0 {
			grid.MarkCell(cell, "done") // a given digit: it never changes
		}
	}
	solved := solve(grid, t, 0)
	if !solved {
		t.Note("Every digit has been tried in the first empty cell: the puzzle has no solution")
	}
	return solved
}

// solve fills the empty cells numbered start and above, in reading order.
func solve(grid *algoviz.Grid, t *algoviz.Tracer, start int) bool {
	cell := nextEmpty(grid, start)
	if cell == grid.Size() {
		return true // no empty cell is left
	}
	r := grid.Row(cell)
	c := grid.Col(cell)
	t.Enter("solve", "r", r, "c", c)
	grid.Mark(r, c, "active")
	for digit := 1; digit <= grid.Rows(); digit++ {
		if allowed(grid, r, c, digit) {
			grid.Set(r, c, digit)
			if solve(grid, t, cell+1) {
				grid.Mark(r, c, "done")
				t.Exit()
				return true
			}
			grid.Set(r, c, 0) // backtrack: the cells after this one cannot be filled
		}
	}
	grid.Mark(r, c, "idle")
	t.Exit()
	return false
}

// nextEmpty is the first empty cell numbered start or above, or the number of cells if there is none.
func nextEmpty(grid *algoviz.Grid, start int) int {
	cell := start
	for cell < grid.Size() && grid.Value(grid.Row(cell), grid.Col(cell)) != 0 {
		cell++
	}
	return cell
}

// allowed: is the digit absent from this cell's row, column and box?
func allowed(grid *algoviz.Grid, r, c, digit int) bool {
	n := grid.Rows()
	box := 3
	if n == 4 {
		box = 2
	}
	top := r - r%box
	left := c - c%box
	for k := 0; k < n; k++ {
		if grid.Value(r, k) == digit || grid.Value(k, c) == digit {
			return false
		}
		if grid.Value(top+k/box, left+k%box) == digit {
			return false
		}
	}
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solvePuzzle(t.Grid("grid", input.Get("grid")), t)
}
