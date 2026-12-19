// N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking.
package nqueens

import (
	"strconv"

	"algoviz"
)

// solve returns the column of the queen in each row for the first solution found, or an empty
// list if there is none.
func solve(n int, t *algoviz.Tracer) []int {
	var rows, cols []string
	for k := 0; k < n; k++ {
		rows = append(rows, strconv.Itoa(k+1))
		cols = append(cols, string(rune('a'+k)))
	}
	board := t.Table("board", rows, cols)
	var queens []int // queens[r] is the column of the queen in row r
	if place(board, t, &queens, 0) {
		for row := 0; row < n; row++ {
			board.Mark(row, queens[row], "done")
		}
	} else {
		t.Note("Every square of the first row has been tried: the queens do not fit")
	}
	return queens
}

// place puts a queen in this row and in every row below it. Returns false if that cannot be done.
func place(board *algoviz.Grid, t *algoviz.Tracer, queens *[]int, row int) bool {
	t.Enter("place", "row", row)
	n := board.Rows()
	if row == n {
		t.Exit()
		return true // every row has its queen
	}
	for col := 0; col < n; col++ {
		if attacked(*queens, row, col) {
			board.Mark(row, col, "rejected")
			continue
		}
		*queens = append(*queens, col)
		board.Set(row, col, 1)
		board.Mark(row, col, "active")
		if place(board, t, queens, row+1) {
			t.Exit()
			return true
		}
		*queens = (*queens)[:len(*queens)-1] // backtrack: the rows below cannot be completed with a queen here
		board.Set(row, col, 0)
		board.Mark(row, col, "rejected")
	}
	for col := 0; col < n; col++ {
		board.Mark(row, col, "idle") // the row is exhausted: wipe it before going back up
	}
	t.Exit()
	return false
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// attacked: does a queen in an earlier row share this square's column or one of its diagonals?
func attacked(queens []int, row, col int) bool {
	for r := range queens {
		if queens[r] == col || abs(queens[r]-col) == row-r {
			return true
		}
	}
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("n").Int(), t)
}
