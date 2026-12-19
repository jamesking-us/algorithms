// Saddleback search: find a value in a matrix whose rows and columns are sorted, from the
// top-right corner.
package saddlebacksearch

import "algoviz"

// search returns the row and column of target in m, or (-1, -1) if it is absent.
//
// Every row of m rises from left to right and every column rises from top to bottom.
func search(m *algoviz.Grid, t *algoviz.Tracer, target int) (int, int) {
	t.Set("target", target)
	r := 0
	c := m.Cols() - 1
	for r < m.Rows() && c >= 0 {
		value := m.Get(r, c)
		if value == target {
			m.Mark(r, c, "path")
			return r, c
		}
		if value > target {
			// Everything below in this column is larger still: rule the column out.
			for below := r; below < m.Rows(); below++ {
				m.Mark(below, c, "rejected")
			}
			c--
		} else {
			// Everything to the left in this row is smaller still: rule the row out.
			for left := c; left >= 0; left-- {
				m.Mark(r, left, "rejected")
			}
			r++
		}
	}
	t.Note("The search walked off the matrix: the target is not in it")
	return -1, -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	search(t.Grid("matrix", input.Get("matrix")), t, input.Get("target").Int())
}
