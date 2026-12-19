// LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.
//
// Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
// used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
// is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
// by Ux = y (back substitution). A second right-hand side costs only the two substitutions.
package ludecomposition

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
)

const epsilon = 1e-9 // a pivot smaller than this counts as zero

// swapRows exchanges the first columns entries of rows a and b.
func swapRows(m *algoviz.Grid, a, b, columns int) {
	for j := 0; j < columns; j++ {
		upper := m.RealValue(a, j)
		lower := m.RealValue(b, j)
		m.SetReal(a, j, lower)
		m.SetReal(b, j, upper)
	}
}

// decompose factors in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.
// It returns false if the matrix is singular (no pivot can be found for some column).
func decompose(u, l *algoviz.Grid, order *algoviz.Array, t *algoviz.Tracer) bool {
	n := u.Rows()
	for i := 0; i < n; i++ {
		l.SetReal(i, i, 1.0) // Doolittle's choice: L has ones on its diagonal
	}
	for k := 0; k < n; k++ {
		// Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
		pivotRow := k
		largest := math.Abs(u.GetReal(k, k))
		for i := k + 1; i < n; i++ {
			size := math.Abs(u.GetReal(i, k))
			if size > largest {
				pivotRow = i
				largest = size
			}
		}
		if largest < epsilon {
			for i := k; i < n; i++ {
				u.Mark(i, k, "rejected")
			}
			t.Note("Column " + strconv.Itoa(k+1) +
				" has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal")
			return false
		}
		if pivotRow != k {
			t.Note("Swap rows " + strconv.Itoa(k+1) + " and " + strconv.Itoa(pivotRow+1) + ", in U and in the part of L already filled")
			swapRows(u, k, pivotRow, n)
			swapRows(l, k, pivotRow, k)
			order.Swap(k, pivotRow)
		}
		u.Mark(k, k, "pivot")
		pivot := u.RealValue(k, k)
		// Clear column k below the pivot, and remember each multiplier in L.
		for i := k + 1; i < n; i++ {
			factor := u.GetReal(i, k) / pivot
			l.SetReal(i, k, factor)
			for j := k + 1; j < n; j++ {
				above := u.GetReal(k, j)
				here := u.GetReal(i, j)
				u.SetReal(i, j, here-factor*above)
			}
			u.SetReal(i, k, 0.0)
		}
		u.Mark(k, k, "done")
	}
	return true
}

// solve solves with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in.
func solve(u, l *algoviz.Grid, order *algoviz.Array, vectors *algoviz.Grid) []float64 {
	n := u.Rows()
	for i := 0; i < n; i++ {
		source := order.Get(i) - 1
		entry := vectors.GetReal(source, 0)
		vectors.SetReal(i, 1, entry) // Pb: b in the pivoted order
	}
	// Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
	for i := 0; i < n; i++ {
		total := vectors.GetReal(i, 1)
		for j := 0; j < i; j++ {
			entry := l.GetReal(i, j)
			known := vectors.GetReal(j, 2)
			total -= entry * known
		}
		vectors.SetReal(i, 2, total)
	}
	// Back substitution, Ux = y, bottom row first.
	x := make([]float64, n)
	for i := n - 1; i >= 0; i-- {
		total := vectors.GetReal(i, 2)
		for j := i + 1; j < n; j++ {
			entry := u.GetReal(i, j)
			known := vectors.GetReal(j, 3)
			total -= entry * known
		}
		x[i] = total / u.GetReal(i, i)
		vectors.SetReal(i, 3, x[i])
		vectors.Mark(i, 3, "done")
	}
	return x
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	matrix := input.Get("matrix").Items()
	n := len(matrix)
	var labels, quoted, rows []string
	equations := make([]int, n)
	for i := 0; i < n; i++ {
		labels = append(labels, strconv.Itoa(i+1))
		quoted = append(quoted, "\""+strconv.Itoa(i+1)+"\"")
		var entries []string
		for _, entry := range matrix[i].Items() {
			entries = append(entries, strconv.FormatFloat(entry.Float(), 'g', -1, 64))
		}
		rows = append(rows, "["+strings.Join(entries, ", ")+"]")
		equations[i] = i + 1
	}
	names := "[" + strings.Join(quoted, ", ") + "]"
	u := t.Grid("U", algoviz.MustParseJSON("{\"values\": ["+strings.Join(rows, ", ")+"], \"row_labels\": "+names+
		", \"col_labels\": "+names+"}"))
	l := t.Table("L", labels, labels)
	order := t.Array("order", equations)
	vectors := t.Table("vectors", labels, []string{"b", "Pb", "y", "x"})
	for i := 0; i < n; i++ {
		vectors.SetReal(i, 0, input.Get("b").At(i).Float())
	}
	if decompose(u, l, order, t) {
		solve(u, l, order, vectors)
	}
}
