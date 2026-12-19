// Minimum path sum: the cheapest way across a grid of costs, moving only right or down.
package minimumpathsum

import (
	"slices"
	"strconv"

	"algoviz"
)

// numbers gives the labels 0, 1, ..., count - 1.
func numbers(count int) []string {
	var labels []string
	for k := 0; k < count; k++ {
		labels = append(labels, strconv.Itoa(k))
	}
	return labels
}

// solve returns the cells, as numbers, of a cheapest path from the top left corner to the bottom right one.
func solve(cost *algoviz.Grid, t *algoviz.Tracer) []int {
	rows := cost.Rows()
	cols := cost.Cols()
	total := t.Table("total", numbers(rows), numbers(cols))
	// total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

	for r := 0; r < rows; r++ {
		for c := 0; c < cols; c++ {
			here := cost.Get(r, c)
			if r == 0 && c == 0 {
				total.Set(r, c, here)
			} else if r == 0 {
				left := total.Get(r, c-1)
				total.Set(r, c, left+here) // the top row is reached only from the left
			} else if c == 0 {
				above := total.Get(r-1, c)
				total.Set(r, c, above+here) // the left column is reached only from above
			} else {
				above := total.Get(r-1, c)
				left := total.Get(r, c-1)
				total.Set(r, c, min(above, left)+here)
			}
		}
	}
	t.Set("cheapest", total.Value(rows-1, cols-1))

	// Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
	var path []int
	r := rows - 1
	c := cols - 1
	for {
		total.Mark(r, c, "path")
		cost.Mark(r, c, "path")
		path = append(path, cost.Cell(r, c))
		if r == 0 && c == 0 {
			break
		}
		if r == 0 {
			c--
		} else if c == 0 {
			r--
		} else if total.Value(r-1, c) <= total.Value(r, c-1) {
			r--
		} else {
			c--
		}
	}
	slices.Reverse(path)
	return path
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(t.Grid("cost", input.Get("cost")), t)
}
