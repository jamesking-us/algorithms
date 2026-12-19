// Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up.
package hungarianalgorithm

import (
	"strconv"

	"algoviz"
)

type hungarian struct {
	table *algoviz.Grid
	n     int
	colOf []int // the column matched to each row, or -1
	rowOf []int // the row matched to each column, or -1
}

// reduceRows takes each row's smallest entry away from the whole row.
func (h *hungarian) reduceRows() {
	table, n := h.table, h.n
	for r := 0; r < n; r++ {
		smallest := table.Get(r, 0)
		for c := 1; c < n; c++ {
			value := table.Get(r, c)
			smallest = min(smallest, value)
		}
		if smallest > 0 {
			for c := 0; c < n; c++ {
				table.Set(r, c, table.Value(r, c)-smallest)
			}
		}
	}
}

// reduceColumns takes each column's smallest entry away from the whole column.
func (h *hungarian) reduceColumns() {
	table, n := h.table, h.n
	for c := 0; c < n; c++ {
		smallest := table.Get(0, c)
		for r := 1; r < n; r++ {
			value := table.Get(r, c)
			smallest = min(smallest, value)
		}
		if smallest > 0 {
			for r := 0; r < n; r++ {
				table.Set(r, c, table.Value(r, c)-smallest)
			}
		}
	}
}

// matchZeros finds as many zeros as possible with no two in the same row or column: a largest
// matching of rows to columns, in colOf and rowOf. Each row in turn looks for a free column,
// moving earlier rows to other zeros if it must.
func (h *hungarian) matchZeros() {
	h.colOf = make([]int, h.n)
	h.rowOf = make([]int, h.n)
	for i := 0; i < h.n; i++ {
		h.colOf[i] = -1
		h.rowOf[i] = -1
	}
	for r := 0; r < h.n; r++ {
		h.place(r, make([]bool, h.n))
	}
}

func (h *hungarian) place(r int, tried []bool) bool {
	for c := 0; c < h.n; c++ {
		if h.table.Value(r, c) == 0 && !tried[c] {
			tried[c] = true
			if h.rowOf[c] == -1 || h.place(h.rowOf[c], tried) {
				h.colOf[r] = c
				h.rowOf[c] = r
				return true
			}
		}
	}
	return false
}

// coverZeros finds the fewest lines through rows and columns that cover every zero (König's
// construction): returns covered rows, covered columns. Start from the rows without a matched
// zero. From a reached row, every zero leads to its column; from a reached column, its matched
// zero leads back to a row. The lines are the rows not reached and the columns reached: one line
// through each matched zero.
func (h *hungarian) coverZeros() ([]bool, []bool) {
	n := h.n
	reachedRow := make([]bool, n)
	reachedCol := make([]bool, n)
	var work []int
	for r := 0; r < n; r++ {
		reachedRow[r] = h.colOf[r] == -1
		if reachedRow[r] {
			work = append(work, r)
		}
	}
	for next := 0; next < len(work); next++ { // the list grows while it is being read
		r := work[next]
		for c := 0; c < n; c++ {
			if h.table.Value(r, c) == 0 && !reachedCol[c] {
				reachedCol[c] = true
				back := h.rowOf[c] // never -1: a free column here would extend the matching
				reachedRow[back] = true
				work = append(work, back)
			}
		}
	}
	coveredRow := make([]bool, n)
	for r := 0; r < n; r++ {
		coveredRow[r] = !reachedRow[r]
	}
	return coveredRow, reachedCol
}

// assign returns the job given to each worker in a cheapest assignment. costs holds what each
// worker (row) charges for each job (column). table starts as a copy of it and is reduced in
// place: an assignment that is cheapest for one is cheapest for the other.
func assign(costs, table *algoviz.Grid, t *algoviz.Tracer) []int {
	h := &hungarian{table: table, n: table.Rows()}
	n := h.n
	h.reduceRows()
	h.reduceColumns()

	for {
		h.matchZeros()
		matched := 0
		for r := 0; r < n; r++ {
			if h.colOf[r] != -1 {
				table.Mark(r, h.colOf[r], "frontier")
				matched++
			}
		}
		t.Set("independent zeros", matched)
		if matched == n {
			break
		}

		coveredRow, coveredCol := h.coverZeros()
		t.Note(strconv.Itoa(matched) + " lines cover every zero, fewer than " + strconv.Itoa(n) + ": the zeros cannot yet give everyone a job")
		for r := 0; r < n; r++ {
			for c := 0; c < n; c++ {
				if (coveredRow[r] || coveredCol[c]) && h.colOf[r] != c {
					table.Mark(r, c, "rejected")
				}
			}
		}

		smallest := -1
		smallestR := 0
		smallestC := 0
		for r := 0; r < n; r++ {
			for c := 0; c < n; c++ {
				if !coveredRow[r] && !coveredCol[c] {
					value := table.Get(r, c)
					if smallest == -1 || value < smallest {
						smallest = value
						smallestR = r
						smallestC = c
					}
				}
			}
		}
		table.Mark(smallestR, smallestC, "pivot")
		t.Set("smallest uncovered", smallest)

		// Take it from every uncovered entry and give it to every entry under two lines.
		for r := 0; r < n; r++ {
			for c := 0; c < n; c++ {
				if !coveredRow[r] && !coveredCol[c] {
					table.Set(r, c, table.Value(r, c)-smallest)
				} else if coveredRow[r] && coveredCol[c] {
					table.Set(r, c, table.Value(r, c)+smallest)
				}
			}
		}
		for r := 0; r < n; r++ {
			for c := 0; c < n; c++ {
				if coveredRow[r] || coveredCol[c] || (r == smallestR && c == smallestC) {
					table.Mark(r, c, "idle")
				}
			}
		}
	}

	total := 0
	for r := 0; r < n; r++ {
		table.Mark(r, h.colOf[r], "done")
		costs.Mark(r, h.colOf[r], "done")
		total += costs.Get(r, h.colOf[r])
	}
	t.Set("total cost", total)
	return h.colOf
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	costs := t.Grid("costs", input.Get("costs"))
	table := t.Grid("reduced", input.Get("costs"))
	assign(costs, table, t)
}
