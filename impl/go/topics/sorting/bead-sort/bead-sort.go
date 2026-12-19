// Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows.
package beadsort

import (
	"strconv"

	"algoviz"
)

const bead = "●"

// sort sorts a, whose values are non-negative and at most the number of rods (beads.Cols()).
func sort(a *algoviz.Array, beads *algoviz.Grid, t *algoviz.Tracer) {
	n := a.Len()
	rods := beads.Cols()
	// Thread the beads: row i holds a[i] beads, pushed against the left.
	t.Note("Thread a[i] beads onto row i, one on each of the first a[i] rods")
	held := make([][]bool, n) // held[r][c]: is there a bead at row r on rod c?
	for r := range held {
		held[r] = make([]bool, rods)
	}
	for i := 0; i < n; i++ {
		value := a.Get(i)
		for c := 0; c < value; c++ {
			beads.SetText(i, c, bead)
			held[i][c] = true
		}
	}
	// Let the beads fall: on every rod they slide down and pile up at the bottom.
	t.Note("Let the beads fall: on each rod they slide down and pile up from the bottom row")
	for c := 0; c < rods; c++ {
		t.Set("rod", c+1)
		count := 0
		for r := 0; r < n; r++ {
			if held[r][c] {
				count++
			}
		}
		t.Set("beads on the rod", count)
		for r := 0; r < n; r++ {
			below := r >= n-count // after the fall the bottom `count` rows of the rod hold a bead
			if held[r][c] && !below {
				beads.Clear(r, c)
			} else if below && !held[r][c] {
				beads.SetText(r, c, bead)
			}
			held[r][c] = below
		}
	}
	t.Set("rod", nil)
	t.Set("beads on the rod", nil)
	// Read the rows from the top: each row now holds the next smallest value.
	t.Note("Read the rows from the top: count the beads in each")
	for r := 0; r < n; r++ {
		count := 0
		for count < rods && held[r][count] {
			count++
		}
		a.Set(r, count)
		a.Mark(r, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	values := input.Get("values").Ints()
	rods := 0
	for _, v := range values {
		rods = max(rods, v)
	}
	a := t.Array("a", values)
	rows := []string{}
	for i := range values {
		rows = append(rows, strconv.Itoa(i))
	}
	cols := []string{}
	for c := 0; c < rods; c++ {
		cols = append(cols, strconv.Itoa(c+1))
	}
	sort(a, t.Table("beads", rows, cols), t)
}
