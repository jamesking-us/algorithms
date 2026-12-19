// A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n).
package segmenttree

import "algoviz"

// segmentTree answers range sums over an array of integers, with point updates.
//
// The tree is stored in an array: the root is tree[0] and the children of tree[i] are
// tree[2i+1] and tree[2i+2]. The last leaves cells are the leaves, and leaf k is values[k].
type segmentTree struct {
	t          *algoviz.Tracer
	n          int
	leaves     int
	tree       *algoviz.Array
	values     *algoviz.Array
	marked     []int // tree nodes the last operation marked
	queryShown bool
}

func newSegmentTree(t *algoviz.Tracer, values []int) *segmentTree {
	st := &segmentTree{t: t, n: len(values)}
	st.leaves = leavesFor(st.n)
	st.tree = t.Array("tree", make([]int, 2*st.leaves-1), "heap")
	st.values = t.Array("values", values)
	st.build()
	return st
}

// rangeSum returns the sum of values[lo..hi], both ends included.
func (st *segmentTree) rangeSum(lo, hi int) int {
	st.clearMarks()
	st.values.Range("query", lo, hi)
	st.queryShown = true
	total := st.sum(0, 0, st.leaves-1, lo, hi)
	st.t.Set("sum", total)
	return total
}

// update sets values[index] and repairs the sums on the path from its leaf up to the root.
func (st *segmentTree) update(index, value int) {
	st.clearMarks()
	if st.queryShown {
		st.values.Range("query", 0, -1)
		st.queryShown = false
	}
	st.values.Set(index, value)
	node := st.leaves - 1 + index
	width := 1 // how many values the node stands for
	st.showSpan(index, index)
	st.mark(node, "active")
	st.tree.Set(node, value)
	for node > 0 {
		node = (node - 1) / 2
		width *= 2
		nodeLo := index - index%width
		st.showSpan(nodeLo, nodeLo+width-1)
		st.mark(node, "active")
		left := st.tree.Get(2*node + 1)
		right := st.tree.Get(2*node + 2)
		st.tree.Set(node, left+right)
	}
}

// leavesFor is the smallest power of two that is at least n, so that all the leaves are on the
// bottom level.
func leavesFor(n int) int {
	leaves := 1
	for leaves < n {
		leaves *= 2
	}
	return leaves
}

// build copies the values into the leaves, then gives every parent the sum of its two children.
func (st *segmentTree) build() {
	st.t.Note("Build: copy the values into the leaves")
	firstLeaf := st.leaves - 1
	for k := 0; k < st.n; k++ {
		st.tree.Set(firstLeaf+k, st.values.Get(k))
	}
	st.t.Note("Then every parent, from the last one back to the root, gets the sum of its two children")
	for node := firstLeaf - 1; node >= 0; node-- {
		left := st.tree.Get(2*node + 1)
		right := st.tree.Get(2*node + 2)
		st.tree.Set(node, left+right)
	}
}

// sum returns the sum of the part of values[lo..hi] that lies under a node. The node stands for
// values[nodeLo..nodeHi].
func (st *segmentTree) sum(node, nodeLo, nodeHi, lo, hi int) int {
	st.showSpan(nodeLo, nodeHi)
	if hi < nodeLo || nodeHi < lo {
		st.mark(node, "rejected") // no overlap: nothing under this node is wanted
		return 0
	}
	if lo <= nodeLo && nodeHi <= hi {
		st.mark(node, "path") // entirely inside the query: its sum is used whole
		return st.tree.Get(node)
	}
	st.mark(node, "active") // partly inside: ask both children
	mid := (nodeLo + nodeHi) / 2
	left := st.sum(2*node+1, nodeLo, mid, lo, hi)
	right := st.sum(2*node+2, mid+1, nodeHi, lo, hi)
	return left + right
}

// showSpan shows which of the values a tree node stands for.
func (st *segmentTree) showSpan(nodeLo, nodeHi int) {
	st.values.Range("node", nodeLo, min(nodeHi, st.n-1))
}

func (st *segmentTree) mark(node int, state string) {
	st.tree.Mark(node, state)
	st.marked = append(st.marked, node)
}

// clearMarks removes the marks the previous operation left on the tree.
func (st *segmentTree) clearMarks() {
	for _, node := range st.marked {
		st.tree.Mark(node, "idle")
	}
	st.marked = st.marked[:0]
}

func apply(st *segmentTree, operation algoviz.JSON) {
	switch operation.At(0).Str() {
	case "range_sum":
		st.rangeSum(operation.At(1).Int(), operation.At(2).Int())
	case "update":
		st.update(operation.At(1).Int(), operation.At(2).Int())
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	st := newSegmentTree(t, input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		apply(st, operation)
	}
}
