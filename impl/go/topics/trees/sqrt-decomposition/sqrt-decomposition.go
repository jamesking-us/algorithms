// Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers.
package sqrtdecomposition

import (
	"strconv"

	"algoviz"
)

// decomposition answers range sums with point updates over blocks of size values.
//
// Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
// blocks[k] is their sum. size is the smallest number whose square is at least n.
type decomposition struct {
	t      *algoviz.Tracer
	n      int
	size   int
	count  int
	values *algoviz.Array
	blocks *algoviz.Array
	marked []int // blocks the last operation marked
}

func newDecomposition(t *algoviz.Tracer, values []int) *decomposition {
	d := &decomposition{t: t, n: len(values)}
	d.size = blockSize(d.n)
	d.count = (d.n + d.size - 1) / d.size
	d.values = t.Array("values", values)
	d.blocks = t.Array("blocks", make([]int, d.count))
	d.t.Set("block size", d.size)
	d.build()
	return d
}

// rangeSum returns the sum of values[lo..hi], both ends included.
func (d *decomposition) rangeSum(lo, hi int) int {
	d.clearMarks()
	d.values.Range("query", lo, hi)
	first := lo / d.size
	last := hi / d.size
	total := 0
	if first == last {
		d.t.Note("Both ends are in one block: add up the values one by one")
		total += d.addValues(first, lo, hi)
	} else {
		_, firstHi := d.block(first)
		total += d.addValues(first, lo, firstHi)
		for k := first + 1; k < last; k++ {
			d.mark(k, "path") // a whole block inside the query: its sum is used as it is
			loK, hiK := d.block(k)
			d.values.Range("block", loK, hiK)
			total += d.blocks.Get(k)
		}
		lastLo, _ := d.block(last)
		total += d.addValues(last, lastLo, hi)
	}
	d.values.Range("block", 0, -1)
	d.t.Set("sum", total)
	return total
}

// update sets values[index]: its block's sum changes by the difference.
func (d *decomposition) update(index, value int) {
	d.clearMarks()
	d.values.Range("query", 0, -1)
	old := d.values.Get(index)
	d.values.Set(index, value)
	k := index / d.size
	d.mark(k, "active")
	blockSum := d.blocks.Get(k)
	d.blocks.Set(k, blockSum+value-old)
}

func blockSize(n int) int {
	size := 1
	for size*size < n {
		size++
	}
	return size
}

// build makes each block's sum, one block at a time.
func (d *decomposition) build() {
	d.t.Note("Cut " + strconv.Itoa(d.n) + " values into blocks of " + strconv.Itoa(d.size) + ", and add up each block")
	for k := 0; k < d.count; k++ {
		lo, hi := d.block(k)
		d.values.Range("block", lo, hi)
		total := 0
		for i := lo; i <= hi; i++ {
			total += d.values.Get(i)
		}
		d.blocks.Set(k, total)
	}
	d.values.Range("block", 0, -1)
}

// block returns the first and last positions of block k.
func (d *decomposition) block(k int) (int, int) { return k * d.size, min((k+1)*d.size, d.n) - 1 }

// addValues: part of block k is in the query: add up just those values.
func (d *decomposition) addValues(k, lo, hi int) int {
	d.mark(k, "active")
	d.values.Range("block", lo, hi)
	total := 0
	for i := lo; i <= hi; i++ {
		total += d.values.Get(i)
	}
	return total
}

func (d *decomposition) mark(k int, state string) {
	d.blocks.Mark(k, state)
	d.marked = append(d.marked, k)
}

func (d *decomposition) clearMarks() {
	for _, k := range d.marked {
		d.blocks.Mark(k, "idle")
	}
	d.marked = d.marked[:0]
}

func apply(d *decomposition, operation algoviz.JSON) {
	switch operation.At(0).Str() {
	case "range_sum":
		d.rangeSum(operation.At(1).Int(), operation.At(2).Int())
	case "update":
		d.update(operation.At(1).Int(), operation.At(2).Int())
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	d := newDecomposition(t, input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		apply(d, operation)
	}
}
