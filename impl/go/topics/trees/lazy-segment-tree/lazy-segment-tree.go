// A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n).
package lazysegmenttree

import (
	"strconv"

	"algoviz"
)

// tree answers range sums over an array of integers, with range additions.
//
// Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves may
// also hold a pending addition, its tag (shown beside it): an amount already added to every
// value of the stretch, and so to the node's sum, but not yet to the sums below it. Before
// anything goes below a tagged node, the tag is pushed down to its two children.
type tree struct {
	t       *algoviz.Tracer
	n       int
	values  *algoviz.Array
	nodes   *algoviz.Nodes
	root    *algoviz.Node
	pending []int           // the tag of each node, by node id
	marked  []*algoviz.Node // nodes the last operation marked
}

func newTree(t *algoviz.Tracer, values []int) *tree {
	tr := &tree{t: t, n: len(values)}
	tr.values = t.Array("values", values)
	tr.nodes = t.Nodes("tree", "tree")
	t.Note("Build: each node gets the sum of its stretch, from its two children")
	tr.root = tr.build(0, tr.n-1)
	tr.nodes.Pointer("root", tr.root)
	t.Note("From here on, values keeps the starting values: additions are recorded only in the tree")
	return tr
}

// rangeAdd adds delta to every one of values[lo..hi].
func (tr *tree) rangeAdd(lo, hi, delta int) {
	tr.start(lo, hi)
	tr.t.Note("Add " + strconv.Itoa(delta) + " to every value from " + strconv.Itoa(lo) + " to " + strconv.Itoa(hi))
	tr.add(tr.root, 0, tr.n-1, lo, hi, delta)
}

// rangeSum returns the sum of values[lo..hi], both ends included, with every addition so far.
func (tr *tree) rangeSum(lo, hi int) int {
	tr.start(lo, hi)
	total := tr.sum(tr.root, 0, tr.n-1, lo, hi)
	tr.t.Set("sum", total)
	return total
}

// build makes the subtree for values[lo..hi].
func (tr *tree) build(lo, hi int) *algoviz.Node {
	if lo == hi {
		value := tr.values.Get(lo)
		return tr.create(value)
	}
	node := tr.create(0)
	mid := (lo + hi) / 2
	left := tr.build(lo, mid)
	node.SetLeft(left)
	right := tr.build(mid+1, hi)
	node.SetRight(right)
	leftSum := left.Value()
	rightSum := right.Value()
	node.SetValue(leftSum + rightSum)
	return node
}

func (tr *tree) add(node *algoviz.Node, nodeLo, nodeHi, lo, hi, delta int) {
	tr.showSpan(nodeLo, nodeHi)
	if hi < nodeLo || nodeHi < lo {
		tr.mark(node, "rejected") // no overlap: nothing here changes
		return
	}
	if lo <= nodeLo && nodeHi <= hi {
		tr.mark(node, "path") // entirely inside: change the sum, leave a tag for the children, stop
		tr.apply(node, nodeLo, nodeHi, delta)
		return
	}
	tr.mark(node, "active") // partly inside: the children must be right before they are changed
	tr.pushDown(node, nodeLo, nodeHi)
	mid := (nodeLo + nodeHi) / 2
	tr.add(node.Left(), nodeLo, mid, lo, hi, delta)
	tr.add(node.Right(), mid+1, nodeHi, lo, hi, delta)
	leftSum := node.Left().Value()
	rightSum := node.Right().Value()
	node.SetValue(leftSum + rightSum)
}

func (tr *tree) sum(node *algoviz.Node, nodeLo, nodeHi, lo, hi int) int {
	tr.showSpan(nodeLo, nodeHi)
	if hi < nodeLo || nodeHi < lo {
		tr.mark(node, "rejected")
		return 0
	}
	if lo <= nodeLo && nodeHi <= hi {
		tr.mark(node, "path") // its sum already includes its own tag and every tag above it
		return node.Value()
	}
	tr.mark(node, "active")
	tr.pushDown(node, nodeLo, nodeHi)
	mid := (nodeLo + nodeHi) / 2
	left := tr.sum(node.Left(), nodeLo, mid, lo, hi)
	right := tr.sum(node.Right(), mid+1, nodeHi, lo, hi)
	return left + right
}

// apply adds delta to every value under the node: its sum grows by delta per value, and the
// children are owed delta.
func (tr *tree) apply(node *algoviz.Node, nodeLo, nodeHi, delta int) {
	old := node.Value()
	node.SetValue(old + delta*(nodeHi-nodeLo+1))
	if nodeLo < nodeHi {
		tr.setPending(node, tr.pending[node.ID()]+delta)
	}
}

// pushDown hands the node's tag to its two children, so that their sums are right.
func (tr *tree) pushDown(node *algoviz.Node, nodeLo, nodeHi int) {
	tag := tr.pending[node.ID()]
	if tag == 0 {
		return
	}
	tr.t.Note("Push the tag " + tagText(tag) + " down to both children before going below")
	mid := (nodeLo + nodeHi) / 2
	tr.apply(node.Left(), nodeLo, mid, tag)
	tr.apply(node.Right(), mid+1, nodeHi, tag)
	tr.setPending(node, 0)
}

func (tr *tree) setPending(node *algoviz.Node, tag int) {
	tr.pending[node.ID()] = tag
	node.Note(tagText(tag))
}

// tagText writes +3 or -2, or nothing for no tag.
func tagText(tag int) string {
	if tag == 0 {
		return ""
	}
	if tag > 0 {
		return "+" + strconv.Itoa(tag)
	}
	return strconv.Itoa(tag)
}

func (tr *tree) create(value int) *algoviz.Node {
	tr.pending = append(tr.pending, 0)
	return tr.nodes.Create(value)
}

// start clears the previous operation's marks and shows the new range.
func (tr *tree) start(lo, hi int) {
	for _, node := range tr.marked {
		node.Mark("idle")
	}
	tr.marked = tr.marked[:0]
	tr.values.Range("query", lo, hi)
}

// showSpan shows which of the values a tree node stands for.
func (tr *tree) showSpan(nodeLo, nodeHi int) { tr.values.Range("node", nodeLo, nodeHi) }

func (tr *tree) mark(node *algoviz.Node, state string) {
	node.Mark(state)
	tr.marked = append(tr.marked, node)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t, input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		lo := operation.At(1).Int()
		hi := operation.At(2).Int()
		switch operation.At(0).Str() {
		case "add":
			tr.rangeAdd(lo, hi, operation.At(3).Int())
		case "sum":
			tr.rangeSum(lo, hi)
		}
	}
}
