// A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried.
package persistentsegmenttree

import (
	"strconv"

	"algoviz"
)

// tree answers range sums over every version of an array of integers.
//
// A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed once
// they are finished. An update copies the nodes on the path from a version's root down to the
// changed leaf, about log n of them; each copy links to one new child and to one old child
// that the two versions share. A version is nothing but its root.
type tree struct {
	t      *algoviz.Tracer
	n      int
	values *algoviz.Array
	nodes  *algoviz.Nodes
	roots  []*algoviz.Node // the root of each version
	marked []*algoviz.Node // nodes the last operation marked
}

func newTree(t *algoviz.Tracer, values []int) *tree {
	tr := &tree{t: t, n: len(values)}
	tr.values = t.Array("values", values)
	tr.nodes = t.Nodes("tree", "tree")
	t.Legend("frontier", "New copy")
	t.Legend("tree", "Shared")
	t.Note("Build version 0: each node gets the sum of its stretch, from its two children")
	tr.addVersion(tr.build(0, tr.n-1))
	t.Note("The values show version 0. A new version writes nothing here: only new nodes")
	return tr
}

// update makes a new version: version with values[index] set to value. It returns its number.
func (tr *tree) update(version, index, value int) int {
	tr.clearMarks()
	tr.values.Range("query", 0, -1)
	tr.t.Note("Version " + strconv.Itoa(len(tr.roots)) + ": version " + strconv.Itoa(version) + " with position " +
		strconv.Itoa(index) + " set to " + strconv.Itoa(value))
	root := tr.updateAt(tr.roots[version], 0, tr.n-1, index, value)
	tr.addVersion(root)
	return len(tr.roots) - 1
}

// rangeSum returns the sum of values[lo..hi] in the given version, both ends included.
func (tr *tree) rangeSum(version, lo, hi int) int {
	tr.clearMarks()
	tr.values.Range("query", lo, hi)
	tr.t.Note("Sum positions " + strconv.Itoa(lo) + " to " + strconv.Itoa(hi) + " in version " + strconv.Itoa(version) +
		", starting from its root")
	total := tr.sum(tr.roots[version], 0, tr.n-1, lo, hi)
	tr.t.Set("sum", total)
	return total
}

// build makes the subtree for values[lo..hi].
func (tr *tree) build(lo, hi int) *algoviz.Node {
	if lo == hi {
		value := tr.values.Get(lo)
		return tr.nodes.Create(value)
	}
	node := tr.nodes.Create(0)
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

// updateAt returns a copy of the old subtree for values[lo..hi] with values[index] changed.
// Only the path is copied.
func (tr *tree) updateAt(old *algoviz.Node, lo, hi, index, value int) *algoviz.Node {
	tr.showSpan(lo, hi)
	if lo == hi {
		leaf := tr.nodes.Create(value)
		tr.mark(leaf, "frontier")
		return leaf
	}
	oldSum := old.Value()
	copied := tr.nodes.Create(oldSum) // the same sum for now, and soon the same children but one
	tr.mark(copied, "frontier")
	mid := (lo + hi) / 2
	if index <= mid {
		shared := old.Right()
		copied.SetRight(shared)
		tr.mark(shared, "tree")
		changed := tr.updateAt(old.Left(), lo, mid, index, value)
		copied.SetLeft(changed)
	} else {
		shared := old.Left()
		copied.SetLeft(shared)
		tr.mark(shared, "tree")
		changed := tr.updateAt(old.Right(), mid+1, hi, index, value)
		copied.SetRight(changed)
	}
	tr.showSpan(lo, hi)
	leftSum := copied.Left().Value()
	rightSum := copied.Right().Value()
	copied.SetValue(leftSum + rightSum)
	return copied
}

func (tr *tree) sum(node *algoviz.Node, nodeLo, nodeHi, lo, hi int) int {
	tr.showSpan(nodeLo, nodeHi)
	if hi < nodeLo || nodeHi < lo {
		tr.mark(node, "rejected") // no overlap
		return 0
	}
	if lo <= nodeLo && nodeHi <= hi {
		tr.mark(node, "path") // entirely inside: its sum is used whole
		return node.Value()
	}
	tr.mark(node, "active")
	mid := (nodeLo + nodeHi) / 2
	left := tr.sum(node.Left(), nodeLo, mid, lo, hi)
	right := tr.sum(node.Right(), mid+1, nodeHi, lo, hi)
	return left + right
}

func (tr *tree) addVersion(root *algoviz.Node) {
	tr.nodes.Pointer("v"+strconv.Itoa(len(tr.roots)), root)
	tr.roots = append(tr.roots, root)
}

// showSpan shows which of the positions a tree node stands for.
func (tr *tree) showSpan(nodeLo, nodeHi int) { tr.values.Range("node", nodeLo, nodeHi) }

func (tr *tree) mark(node *algoviz.Node, state string) {
	node.Mark(state)
	tr.marked = append(tr.marked, node)
}

func (tr *tree) clearMarks() {
	for _, node := range tr.marked {
		node.Mark("idle")
	}
	tr.marked = tr.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t, input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		a := operation.At(1).Int()
		b := operation.At(2).Int()
		c := operation.At(3).Int()
		switch operation.At(0).Str() {
		case "update":
			tr.update(a, b, c)
		case "sum":
			tr.rangeSum(a, b, c)
		}
	}
}
