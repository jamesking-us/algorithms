// A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks.
package sparsetable

import (
	"strconv"

	"algoviz"
)

func rowLabels(levels int) []string {
	var rows []string
	for k := 0; k < levels; k++ {
		rows = append(rows, "len "+strconv.Itoa(1<<k))
	}
	return rows
}

func columnLabels(n int) []string {
	var cols []string
	for i := 0; i < n; i++ {
		cols = append(cols, strconv.Itoa(i))
	}
	return cols
}

// sparseTable answers range-minimum queries over a fixed array of integers, each in O(1).
//
// sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
// log[m] is the largest k with 2^k <= m. A range of length m is covered exactly by two blocks
// of length 2^log[m]: one that starts at its left end and one that ends at its right end. They
// may overlap, which does not matter for a minimum.
type sparseTable struct {
	t      *algoviz.Tracer
	n      int
	values *algoviz.Array
	log    *algoviz.Array
	levels int
	sparse *algoviz.Grid
	marked [][2]int // cells the last query marked
}

func newSparseTable(t *algoviz.Tracer, values []int) *sparseTable {
	st := &sparseTable{t: t, n: len(values)}
	st.values = t.Array("values", values)
	st.log = t.Array("log", make([]int, st.n+1))
	st.levels = st.buildLog()
	st.sparse = t.Table("sparse", rowLabels(st.levels), columnLabels(st.n))
	t.Legend("path", "Block used")
	st.buildTable()
	return st
}

// rangeMin returns the minimum of values[lo..hi], both ends included: two table reads,
// whatever the length.
func (st *sparseTable) rangeMin(lo, hi int) int {
	st.clearMarks()
	length := hi - lo + 1
	st.values.Range("query", lo, hi)
	k := st.log.Get(length)
	width := 1 << k
	st.t.Note("Length " + strconv.Itoa(length) + ": log[" + strconv.Itoa(length) + "] = " + strconv.Itoa(k) +
		", so two blocks of length " + strconv.Itoa(width) + ", one from " + strconv.Itoa(lo) +
		" and one ending at " + strconv.Itoa(hi))
	st.values.Range("left", lo, lo+width-1)
	st.values.Range("right", hi-width+1, hi)
	left := st.sparse.Get(k, lo)
	st.mark(k, lo)
	right := st.sparse.Get(k, hi-width+1)
	st.mark(k, hi-width+1)
	smallest := min(left, right)
	st.t.Set("min", smallest)
	return smallest
}

// buildLog: log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.
// It returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
func (st *sparseTable) buildLog() int {
	st.log.Mark(0, "rejected") // no range has length 0
	st.t.Note("The log table: log[m] is the largest k with 2^k <= m")
	for m := 2; m <= st.n; m++ {
		half := st.log.Get(m / 2)
		st.log.Set(m, half+1)
	}
	return st.log.Peek(st.n) + 1
}

// buildTable: row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1.
func (st *sparseTable) buildTable() {
	st.t.Note("Row len 1: a block of one value is its own minimum")
	for i := 0; i < st.n; i++ {
		value := st.values.Get(i)
		st.sparse.Set(0, i, value)
	}
	for k := 1; k < st.levels; k++ {
		width := 1 << k
		half := width / 2
		st.t.Note("Row len " + strconv.Itoa(width) + ": the smaller of two blocks of length " + strconv.Itoa(half) +
			" from the row above")
		for i := 0; i+width <= st.n; i++ {
			st.values.Range("block", i, i+width-1)
			left := st.sparse.Get(k-1, i)
			right := st.sparse.Get(k-1, i+half)
			st.sparse.Set(k, i, min(left, right))
		}
	}
	st.values.Range("block", 0, -1)
}

func (st *sparseTable) mark(k, i int) {
	st.sparse.Mark(k, i, "path")
	st.marked = append(st.marked, [2]int{k, i})
}

// clearMarks removes the marks the previous query left on the table.
func (st *sparseTable) clearMarks() {
	for _, cell := range st.marked {
		st.sparse.Mark(cell[0], cell[1], "idle")
	}
	st.marked = st.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	table := newSparseTable(t, input.Get("values").Ints())
	for _, query := range input.Get("queries").Items() {
		table.rangeMin(query.At(0).Int(), query.At(1).Int())
	}
}
