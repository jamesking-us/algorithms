// Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
// row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
// triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
// in time proportional to the entries, not to the size of the matrix.
package sparsematrix

import (
	"algoviz"
	"strconv"
	"strings"
)

// triple is one stored entry: its row, column and value.
type triple struct{ r, c, v int }

// entry is one entry of a row: its column and value.
type entry struct{ column, value int }

// sparseMatrix keeps row r's entries in values[rowStart[r] .. rowStart[r+1]-1], in the columns
// given by the same slots of columns. rowStart has one slot more than there are rows; its last
// slot is the count.
type sparseMatrix struct {
	t        *algoviz.Tracer
	rows     int
	matrix   *algoviz.Grid // the dense picture of the matrix, for showing which entry is touched
	rowStart *algoviz.Array
	columns  *algoviz.Array
	values   *algoviz.Array
}

func newSparseMatrix(t *algoviz.Tracer, rows int, triples []triple, matrix *algoviz.Grid) *sparseMatrix {
	m := &sparseMatrix{
		t:        t,
		rows:     rows,
		matrix:   matrix,
		rowStart: t.Array("row start", make([]int, rows+1)),
		columns:  t.Array("columns", make([]int, len(triples))),
		values:   t.Array("values", make([]int, len(triples))),
	}
	m.build(triples)
	return m
}

// build is a counting sort of the triples by row.
func (m *sparseMatrix) build(triples []triple) {
	// 1. Count the entries in each row, one slot to the right.
	m.t.Note("Count the entries in each row")
	for _, tr := range triples {
		n := m.rowStart.Get(tr.r + 1)
		m.rowStart.Set(tr.r+1, n+1)
	}
	// 2. Running totals: now rowStart[r] is where row r begins.
	m.t.Note("Add up the counts: each row starts where the rows above it end")
	for r := 1; r <= m.rows; r++ {
		before := m.rowStart.Get(r - 1)
		here := m.rowStart.Get(r)
		m.rowStart.Set(r, before+here)
	}
	// 3. Drop each triple into the next free slot of its row, using rowStart[r] as the cursor.
	m.t.Note("Place each entry in the next free slot of its row")
	for _, tr := range triples {
		m.matrix.Mark(tr.r, tr.c, "active")
		k := m.rowStart.Get(tr.r)
		m.columns.Set(k, tr.c)
		m.values.Set(k, tr.v)
		m.rowStart.Set(tr.r, k+1)
		m.matrix.Mark(tr.r, tr.c, "done")
	}
	// 4. Each cursor has moved to where the next row starts: shift them back by one row.
	m.t.Note("Each cursor now points where the next row starts: shift them back by one")
	for r := m.rows; r > 0; r-- {
		start := m.rowStart.Get(r - 1)
		m.rowStart.Set(r, start)
	}
	m.rowStart.Set(0, 0)
}

// row returns the (column, value) entries of row r, read straight from its slots.
func (m *sparseMatrix) row(r int) []entry {
	start := m.rowStart.Get(r)
	end := m.rowStart.Get(r + 1)
	m.columns.Range("row", start, end-1)
	m.values.Range("row", start, end-1)
	var entries []entry
	for k := start; k < end; k++ {
		c := m.columns.Get(k)
		v := m.values.Get(k)
		m.matrix.Mark(r, c, "path")
		entries = append(entries, entry{c, v})
	}
	return entries
}

// multiply computes y = A x: each row's sum runs over that row's stored entries only.
func (m *sparseMatrix) multiply(x, y *algoviz.Array) {
	for r := 0; r < m.rows; r++ {
		start := m.rowStart.Get(r)
		end := m.rowStart.Get(r + 1)
		m.columns.Range("row", start, end-1)
		m.values.Range("row", start, end-1)
		total := 0
		m.t.Set("sum", total)
		for k := start; k < end; k++ {
			c := m.columns.Get(k)
			v := m.values.Get(k)
			xc := x.Get(c)
			m.matrix.Mark(r, c, "active")
			total += v * xc
			m.t.Set("sum", total)
			m.matrix.Mark(r, c, "done")
		}
		y.Set(r, total)
	}
	m.columns.Range("row", 0, -1)
	m.values.Range("row", 0, -1)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	rows := input.Get("rows").Int()
	cols := input.Get("cols").Int()
	var triples []triple
	for _, item := range input.Get("triples").Items() {
		triples = append(triples, triple{item.At(0).Int(), item.At(1).Int(), item.At(2).Int()})
	}
	dense := make([][]string, rows)
	for r := range dense {
		dense[r] = make([]string, cols)
		for c := range dense[r] {
			dense[r][c] = "null"
		}
	}
	for _, tr := range triples {
		dense[tr.r][tr.c] = strconv.Itoa(tr.v)
	}
	var valueRows, rowLabels, colLabels []string
	for r := 0; r < rows; r++ {
		valueRows = append(valueRows, "["+strings.Join(dense[r], ", ")+"]")
		rowLabels = append(rowLabels, "\""+strconv.Itoa(r)+"\"")
	}
	for c := 0; c < cols; c++ {
		colLabels = append(colLabels, "\""+strconv.Itoa(c)+"\"")
	}
	matrix := t.Grid("matrix", algoviz.MustParseJSON("{\"values\": ["+strings.Join(valueRows, ", ")+
		"], \"row_labels\": ["+strings.Join(rowLabels, ", ")+"], \"col_labels\": ["+
		strings.Join(colLabels, ", ")+"]}"))
	t.Set("entries", len(triples))
	csr := newSparseMatrix(t, rows, triples, matrix)
	var x, y *algoviz.Array
	for _, operation := range input.Get("operations").Items() {
		if operation.At(0).Str() == "row" {
			r := operation.At(1).Int()
			entries := csr.row(r)
			if len(entries) > 0 {
				var parts []string
				for _, e := range entries {
					parts = append(parts, strconv.Itoa(e.value)+" in column "+strconv.Itoa(e.column))
				}
				t.Note("Row " + strconv.Itoa(r) + ": " + strings.Join(parts, ", "))
			} else {
				t.Note("Row " + strconv.Itoa(r) + " is empty: it starts where it ends")
			}
		} else {
			if x == nil || y == nil {
				x = t.Array("x", input.Get("vector").Ints())
				y = t.Array("y", make([]int, rows))
			}
			csr.multiply(x, y)
		}
	}
}
