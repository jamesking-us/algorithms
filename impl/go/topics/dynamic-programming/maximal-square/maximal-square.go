// Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left.
package maximalsquare

import (
	"strconv"

	"algoviz"
)

// solve returns the side of a largest all-1 square in the matrix, and the row and column of its
// bottom-right corner.
func solve(matrix *algoviz.Grid, t *algoviz.Tracer) (int, int, int) {
	rows := matrix.Rows()
	cols := matrix.Cols()
	var rowLabels, colLabels []string
	for r := 0; r < rows; r++ {
		rowLabels = append(rowLabels, strconv.Itoa(r))
	}
	for c := 0; c < cols; c++ {
		colLabels = append(colLabels, strconv.Itoa(c))
	}
	side := t.Table("side", rowLabels, colLabels)
	best := 0
	bestR := -1
	bestC := -1
	for r := 0; r < rows; r++ {
		for c := 0; c < cols; c++ {
			if matrix.Get(r, c) == 0 {
				side.Set(r, c, 0) // no square can end on a 0
				continue
			}
			if r == 0 || c == 0 {
				side.Set(r, c, 1) // on the top or left edge only the 1 by 1 square fits
			} else {
				up := side.Get(r-1, c)
				left := side.Get(r, c-1)
				diagonal := side.Get(r-1, c-1)
				// The square ending here is one bigger than the smallest of the three it overlaps.
				side.Set(r, c, 1+min(up, min(left, diagonal)))
			}
			if side.Value(r, c) > best {
				best = side.Value(r, c)
				bestR = r
				bestC = c
				t.Set("largest side", best)
			}
		}
	}

	if best == 0 {
		t.Note("The matrix holds no 1: there is no square")
		return 0, -1, -1
	}
	side.Mark(bestR, bestC, "done")
	for r := bestR - best + 1; r <= bestR; r++ {
		for c := bestC - best + 1; c <= bestC; c++ {
			matrix.Mark(r, c, "path")
		}
	}
	return best, bestR, bestC
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(t.Grid("matrix", input.Get("matrix")), t)
}
