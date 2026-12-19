// QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.
//
// Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
// Subtract from every later column its component along q1, recording the amounts in the first row of R.
// What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
// is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
// less orthogonality to rounding than the classical form, which projects each column onto all earlier q
// at once.
package qrdecomposition

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
)

const epsilon = 1e-9 // a column shorter than this, once the earlier directions are removed, counts as zero

// squareRoot is the square root by Newton's iteration.
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for step := 0; step < 60; step++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// showColumn draws column k of q as an arrow from the origin (only when the columns live in the plane).
func showColumn(plane *algoviz.Plane, q *algoviz.Grid, k int, state string) {
	if plane != nil {
		plane.Path("column "+strconv.Itoa(k+1), [][2]float64{{0.0, 0.0}, {q.RealValue(0, k), q.RealValue(1, k)}}, false, state)
	}
}

// gramSchmidt factors in place: q holds A on entry and Q on return, and r receives R.
// It returns false if the columns are linearly dependent, so that some column has nothing left once the
// directions before it are removed.
func gramSchmidt(q, r *algoviz.Grid, plane *algoviz.Plane, t *algoviz.Tracer) bool {
	m := q.Rows()
	n := q.Cols()
	for k := 0; k < n; k++ {
		// The length of what is left of column k.
		total := 0.0
		for i := 0; i < m; i++ {
			entry := q.GetReal(i, k)
			total += entry * entry
		}
		length := squareRoot(total)
		r.SetReal(k, k, length)
		if length < epsilon {
			r.Mark(k, k, "rejected")
			t.Note("Column " + strconv.Itoa(k+1) + " is a combination of the columns before it: nothing is left to scale")
			return false
		}
		for i := 0; i < m; i++ {
			entry := q.GetReal(i, k)
			q.SetReal(i, k, entry/length)
		}
		for i := 0; i < m; i++ {
			q.Mark(i, k, "done")
		}
		showColumn(plane, q, k, "done")
		// Remove the direction q_k from every later column, recording how much of it each had.
		for j := k + 1; j < n; j++ {
			dot := 0.0
			for i := 0; i < m; i++ {
				unit := q.RealValue(i, k)
				entry := q.GetReal(i, j)
				dot += unit * entry
			}
			r.SetReal(k, j, dot)
			for i := 0; i < m; i++ {
				unit := q.RealValue(i, k)
				entry := q.RealValue(i, j)
				q.SetReal(i, j, entry-dot*unit)
			}
			showColumn(plane, q, j, "active")
		}
	}
	return true
}

// checkOrthonormal fills product with QᵀQ, which is the identity when the columns of Q are orthonormal, and
// returns the largest distance of any entry from the identity's.
func checkOrthonormal(q, product *algoviz.Grid) float64 {
	m := q.Rows()
	n := q.Cols()
	worst := 0.0
	for a := 0; a < n; a++ {
		for b := 0; b < n; b++ {
			dot := 0.0
			for i := 0; i < m; i++ {
				dot += q.RealValue(i, a) * q.RealValue(i, b)
			}
			product.SetReal(a, b, dot)
			expected := 0.0
			if a == b {
				expected = 1.0
			}
			worst = math.Max(worst, math.Abs(dot-expected))
		}
	}
	return worst
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Orthonormal")
	matrix := input.Get("matrix").Items()
	m := len(matrix)
	n := matrix[0].Len()
	var columns, quotedRows, quotedColumns, rows []string
	for i := 0; i < m; i++ {
		quotedRows = append(quotedRows, "\""+strconv.Itoa(i+1)+"\"")
		var entries []string
		for _, entry := range matrix[i].Items() {
			entries = append(entries, strconv.FormatFloat(entry.Float(), 'g', -1, 64))
		}
		rows = append(rows, "["+strings.Join(entries, ", ")+"]")
	}
	for j := 0; j < n; j++ {
		columns = append(columns, strconv.Itoa(j+1))
		quotedColumns = append(quotedColumns, "\""+strconv.Itoa(j+1)+"\"")
	}
	spec := "{\"values\": [" + strings.Join(rows, ", ") + "], \"row_labels\": [" + strings.Join(quotedRows, ", ") +
		"], \"col_labels\": [" + strings.Join(quotedColumns, ", ") + "]}"
	t.Grid("A", algoviz.MustParseJSON(spec))
	q := t.Grid("Q", algoviz.MustParseJSON(spec))
	r := t.Table("R", columns, columns)
	for i := 0; i < n; i++ {
		for j := 0; j < i; j++ {
			r.SetReal(i, j, 0.0) // R is upper triangular: nothing below the diagonal
		}
	}
	var plane *algoviz.Plane
	if m == 2 && input.Has("plane") {
		plane = t.Plane("columns", input.Get("plane"))
		for j := 0; j < n; j++ {
			plane.Path("A column "+strconv.Itoa(j+1), [][2]float64{{0.0, 0.0},
				{matrix[0].At(j).Float(), matrix[1].At(j).Float()}}, false, nil)
			showColumn(plane, q, j, "active")
		}
	}
	if gramSchmidt(q, r, plane, t) {
		product := t.Table("QᵀQ", columns, columns)
		worst := checkOrthonormal(q, product)
		t.Set("largest error in QᵀQ", worst)
		t.Note("QᵀQ is the identity: the columns of Q are orthonormal, and A = QR")
	}
}
