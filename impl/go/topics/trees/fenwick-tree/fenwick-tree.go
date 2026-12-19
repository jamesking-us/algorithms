// A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array.
package fenwicktree

import (
	"strconv"

	"algoviz"
)

// binary writes i in binary, with leading zeros up to digits digits.
func binary(i, digits int) string {
	text := ""
	for bit := digits - 1; bit >= 0; bit-- {
		if (i>>bit)&1 != 0 {
			text += "1"
		} else {
			text += "0"
		}
	}
	return text
}

// fenwickTree answers prefix sums over values[1..n], with point updates. Index 0 is not used.
//
// tree[i] holds the sum of a block of values that ends at i. The block is as long as the
// lowest set bit of i is worth, i & -i: tree[6] covers values[5..6], tree[8] covers values[1..8].
type fenwickTree struct {
	t          *algoviz.Tracer
	n          int
	digits     int
	values     *algoviz.Array
	tree       *algoviz.Array
	marked     []int // tree cells the last operation marked
	queryShown bool
}

func newFenwickTree(t *algoviz.Tracer, values []int) *fenwickTree {
	ft := &fenwickTree{t: t, n: len(values)}
	ft.digits = digitsFor(ft.n)
	ft.values = t.Array("values", oneBased(values))
	ft.tree = t.Array("tree", make([]int, len(values)+1))
	ft.values.Mark(0, "rejected")
	ft.tree.Mark(0, "rejected")
	ft.build()
	return ft
}

// prefixSum returns the sum of values[1..i].
func (ft *fenwickTree) prefixSum(i int) int {
	ft.clearMarks()
	ft.values.Range("query", 1, i)
	ft.queryShown = true
	total := ft.prefix(i, "path")
	ft.t.Set("sum", total)
	return total
}

// rangeSum returns the sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up
// to lo - 1.
func (ft *fenwickTree) rangeSum(lo, hi int) int {
	ft.clearMarks()
	ft.values.Range("query", lo, hi)
	ft.queryShown = true
	upper := ft.prefix(hi, "path")
	lower := ft.prefix(lo-1, "rejected")
	ft.t.Set("sum", strconv.Itoa(upper)+" - "+strconv.Itoa(lower)+" = "+strconv.Itoa(upper-lower))
	return upper - lower
}

// add adds delta to values[i], and to every tree cell whose block contains i.
func (ft *fenwickTree) add(i, delta int) {
	ft.clearMarks()
	if ft.queryShown {
		ft.values.Range("query", 0, -1)
		ft.queryShown = false
	}
	ft.values.Set(i, ft.values.Get(i)+delta)
	for i <= ft.n {
		ft.showBlock(i)
		ft.tree.Set(i, ft.tree.Get(i)+delta)
		ft.mark(i, "active")
		i += i & -i // add the lowest set bit: the next longer block that contains this one
	}
}

// digitsFor is the number of binary digits needed to write any index up to n.
func digitsFor(n int) int {
	digits := 1
	for (1 << digits) <= n {
		digits++
	}
	return digits
}

// oneBased returns the values moved up one place, so that the first one is at index 1.
func oneBased(values []int) []int {
	return append([]int{0}, values...)
}

// build starts every cell with its own value, then adds each finished cell into the next cell
// that covers it.
func (ft *fenwickTree) build() {
	ft.t.Note("Build: every cell starts with its own value")
	for i := 1; i <= ft.n; i++ {
		ft.tree.Set(i, ft.values.Get(i))
	}
	ft.t.Note("Then each cell, in order, is added into the next longer block that contains it")
	for i := 1; i <= ft.n; i++ {
		ft.showBlock(i)
		parent := i + (i & -i)
		if parent <= ft.n {
			blockSum := ft.tree.Get(i)
			ft.tree.Set(parent, ft.tree.Get(parent)+blockSum)
		}
	}
}

// prefix adds up the blocks that tile values[1..i], from the one ending at i back to the start.
func (ft *fenwickTree) prefix(i int, state string) int {
	total := 0
	for i > 0 {
		ft.showBlock(i)
		total += ft.tree.Get(i)
		ft.mark(i, state)
		i -= i & -i // drop the lowest set bit: the block that ends where this one begins
	}
	return total
}

// showBlock shows i in binary and the block of values that tree[i] covers.
func (ft *fenwickTree) showBlock(i int) {
	low := i & -i
	ft.t.Set("i", strconv.Itoa(i)+" (binary "+binary(i, ft.digits)+"), lowest set bit "+strconv.Itoa(low))
	ft.values.Range("block", i-low+1, i)
}

func (ft *fenwickTree) mark(i int, state string) {
	ft.tree.Mark(i, state)
	ft.marked = append(ft.marked, i)
}

// clearMarks removes the marks the previous operation left on the tree.
func (ft *fenwickTree) clearMarks() {
	for _, i := range ft.marked {
		ft.tree.Mark(i, "idle")
	}
	ft.marked = ft.marked[:0]
}

func apply(ft *fenwickTree, operation algoviz.JSON) {
	switch operation.At(0).Str() {
	case "prefix_sum":
		ft.prefixSum(operation.At(1).Int())
	case "range_sum":
		ft.rangeSum(operation.At(1).Int(), operation.At(2).Int())
	case "add":
		ft.add(operation.At(1).Int(), operation.At(2).Int())
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	ft := newFenwickTree(t, input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		apply(ft, operation)
	}
}
