// A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep.
package scapegoattree

import (
	"strconv"

	"algoviz"
)

// depthLimit is the largest h with 1.5^h <= size: no key may be deeper than this. Worked in
// whole numbers, as 3^h <= size * 2^h.
func depthLimit(size int) int {
	h := 0
	threes := 1
	twos := 1
	for threes*3 <= size*twos*2 {
		threes *= 3
		twos *= 2
		h++
	}
	return h
}

// tree holds keys in a binary search tree that stores nothing in its nodes but the keys.
//
// With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of the
// keys under it. Inserting walks down as in any search tree. If the new key ends deeper than
// log base 3/2 of the number of keys, some node on the way down must be unbalanced: walking
// back up and counting subtree sizes finds one, the scapegoat, and its whole subtree is
// rebuilt perfectly balanced. Laid out in order, the keys of the subtree fill the array below
// the tree; the middle one becomes the top and each half is rebuilt the same way.
type tree struct {
	t        *algoviz.Tracer
	nodes    *algoviz.Nodes
	order    *algoviz.Array
	capacity int
	root     *algoviz.Node
	size     int
}

func newTree(t *algoviz.Tracer, capacity int) *tree {
	tr := &tree{t: t, capacity: capacity}
	tr.nodes = t.Nodes("tree", "tree")
	tr.order = t.Array("keys", make([]int, capacity))
	tr.order.Extent(0, tr.capacity)
	return tr
}

// contains reports whether the key is in the tree. The search of any binary search tree.
func (tr *tree) contains(key int) bool {
	cur := tr.root
	found := false
	for cur != nil && !found {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			found = true
		} else if key < here {
			cur = cur.Left()
		} else {
			cur = cur.Right()
		}
	}
	tr.nodes.Drop("cur")
	return found
}

// insert adds a key as a new leaf; if it is too deep, it rebuilds the subtree of a scapegoat
// above it. False if it was there.
func (tr *tree) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.nodes.Create(key)
		tr.nodes.Pointer("root", tr.root)
		tr.size = 1
		tr.t.Set("size", tr.size)
		return true
	}
	var path []*algoviz.Node
	var node *algoviz.Node
	cur := tr.root
	for node == nil {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			tr.nodes.Drop("cur")
			return false
		}
		path = append(path, cur)
		if key < here {
			if cur.Left() == nil {
				node = tr.nodes.Create(key)
				cur.SetLeft(node)
			}
			cur = cur.Left()
		} else {
			if cur.Right() == nil {
				node = tr.nodes.Create(key)
				cur.SetRight(node)
			}
			cur = cur.Right()
		}
	}
	tr.nodes.Drop("cur")
	tr.size++
	depth := len(path)
	limit := depthLimit(tr.size)
	tr.t.Set("size", tr.size)
	tr.t.Set("depth", depth)
	tr.t.Set("depth limit", limit)
	if depth > limit {
		tr.t.Note(strconv.Itoa(key) + " is at depth " + strconv.Itoa(depth) + ", deeper than " +
			strconv.Itoa(limit) + ", the limit for " + strconv.Itoa(tr.size) + " keys: find a scapegoat")
		tr.findScapegoat(node, path)
	}
	return true
}

// findScapegoat walks up from the new node, counting subtree sizes, to the first node with a
// child of more than 2/3 of its size.
func (tr *tree) findScapegoat(node *algoviz.Node, path []*algoviz.Node) {
	child := node
	childSize := 1
	for k := len(path) - 1; k >= 0; k-- {
		parent := path[k]
		sibling := parent.Left()
		if parent.Left() == child {
			sibling = parent.Right()
		}
		parentSize := childSize + count(sibling) + 1
		parent.Note("n=" + strconv.Itoa(parentSize))
		if 3*childSize > 2*parentSize {
			tr.t.Note(strconv.Itoa(parent.Peek()) + " is the scapegoat: " + strconv.Itoa(childSize) + " of the " +
				strconv.Itoa(parentSize) + " keys under it are on one side, more than 2/3")
			parent.Mark("pivot")
			var above *algoviz.Node
			if k > 0 {
				above = path[k-1]
			}
			tr.rebuild(parent, above, parentSize)
			for j := k; j < len(path); j++ {
				path[j].Note("")
			}
			return
		}
		child = parent
		childSize = parentSize
	}
}

// count is the number of keys in a subtree, untraced: a real scapegoat tree counts them by
// walking it.
func count(node *algoviz.Node) int {
	if node == nil {
		return 0
	}
	return 1 + count(node.Left()) + count(node.Right())
}

// rebuild takes the subtree under top apart into a row of keys in order, then builds it again,
// perfectly balanced.
func (tr *tree) rebuild(top, above *algoviz.Node, size int) {
	onLeft := above != nil && above.Left() == top
	if above != nil {
		if onLeft {
			above.SetLeft(nil)
		} else {
			above.SetRight(nil)
		}
	}
	var flat []*algoviz.Node
	tr.flatten(top, &flat)
	newTop := tr.build(flat, 0, size-1)
	tr.order.Range("part", 1, 0)
	top.Mark("idle")
	if above == nil {
		tr.root = newTop
		tr.nodes.Pointer("root", tr.root)
	} else if onLeft {
		above.SetLeft(newTop)
	} else {
		above.SetRight(newTop)
	}
	tr.order.Extent(0, tr.capacity)
}

// flatten is an in-order walk that writes each key into the array and unlinks its node.
func (tr *tree) flatten(node *algoviz.Node, flat *[]*algoviz.Node) {
	left := node.Left()
	right := node.Right()
	if left != nil {
		node.SetLeft(nil)
		tr.flatten(left, flat)
	}
	tr.order.Set(len(*flat), node.Peek())
	*flat = append(*flat, node)
	if right != nil {
		node.SetRight(nil)
		tr.flatten(right, flat)
	}
}

// build puts the middle key of flat[lo..hi] on top, and builds each half the same way below it.
func (tr *tree) build(flat []*algoviz.Node, lo, hi int) *algoviz.Node {
	if lo > hi {
		return nil
	}
	tr.order.Range("part", lo, hi)
	mid := (lo + hi) / 2
	node := flat[mid]
	left := tr.build(flat, lo, mid-1)
	if left != nil {
		node.SetLeft(left)
	}
	right := tr.build(flat, mid+1, hi)
	if right != nil {
		node.SetRight(right)
	}
	return node
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Scapegoat")
	inserts := 0
	for _, operation := range input.Get("operations").Items() {
		if operation.At(0).Str() == "insert" {
			inserts++
		}
	}
	tr := newTree(t, max(1, inserts))
	for _, operation := range input.Get("operations").Items() {
		key := operation.At(1).Int()
		switch operation.At(0).Str() {
		case "insert":
			tr.insert(key)
		case "contains":
			tr.contains(key)
		}
	}
}
