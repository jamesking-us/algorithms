// A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order.
package bplustree

import (
	"slices"
	"strconv"

	"algoviz"
)

// tree holds keys in a B+ tree of a given order: the most children an internal node may have.
//
// A leaf holds at most order - 1 keys and a link to the next leaf on its right. An internal
// node holds at most order - 1 separators and one more child than separators: child i holds
// the keys from separator i - 1 up to, but not including, separator i. Every key is in a leaf,
// and every leaf is at the same depth.
type tree struct {
	t       *algoviz.Tracer
	order   int
	nodes   *algoviz.Nodes
	root    *algoviz.Node
	scanned []*algoviz.Node // leaves still marked by the last range scan
}

func newTree(t *algoviz.Tracer, order int) *tree {
	return &tree{t: t, order: order, nodes: t.Nodes("tree", "tree")}
}

// contains reports whether the key is in the tree. The search always goes down to a leaf.
func (tr *tree) contains(key int) bool {
	tr.clearScan()
	if tr.root == nil {
		return false
	}
	node := tr.root
	tr.nodes.Pointer("cur", node)
	for node.ChildCount() > 0 {
		i := tr.childFor(node, key)
		if i > 0 && node.PeekKey(i-1) == key {
			tr.t.Note(strconv.Itoa(key) +
				" is here only as a signpost: if the key is stored, it is in a leaf below, to the right")
		}
		node = node.ChildAt(i)
		tr.nodes.Pointer("cur", node)
	}
	i := tr.position(node, key)
	found := i < node.KeyCount() && node.PeekKey(i) == key
	tr.nodes.Drop("cur")
	return found
}

// insert adds a key to the leaf where it belongs, then splits any node left too full. False if
// it was there.
func (tr *tree) insert(key int) bool {
	tr.clearScan()
	if tr.root == nil {
		tr.root = tr.nodes.CreateKeys([]int{key})
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	// Walk down to a leaf, remembering each node passed and the child taken from it.
	var path []*algoviz.Node
	var slots []int
	node := tr.root
	tr.nodes.Pointer("cur", node)
	for node.ChildCount() > 0 {
		i := tr.childFor(node, key)
		path = append(path, node)
		slots = append(slots, i)
		node = node.ChildAt(i)
		tr.nodes.Pointer("cur", node)
	}
	i := tr.position(node, key)
	if i < node.KeyCount() && node.PeekKey(i) == key {
		tr.nodes.Drop("cur")
		return false
	}
	keys := slices.Insert(node.Keys(), i, key)
	node.SetKeys(keys)
	tr.nodes.Drop("cur")

	// A node with order keys has one too many. Splitting it adds a separator to the node above.
	if node.KeyCount() == tr.order {
		node = tr.splitLeaf(node, &path, &slots)
		for node.KeyCount() == tr.order {
			node = tr.splitInternal(node, &path, &slots)
		}
	}
	return true
}

// rangeScan appends every key from low to high inclusive to found, in increasing order.
func (tr *tree) rangeScan(low, high int, found *algoviz.List[int]) {
	tr.clearScan()
	if tr.root == nil {
		return
	}
	tr.t.Note("Keys from " + strconv.Itoa(low) + " to " + strconv.Itoa(high) +
		": walk down once, to the leaf where " + strconv.Itoa(low) + " would be")
	leaf := tr.root
	tr.nodes.Pointer("cur", leaf)
	for leaf.ChildCount() > 0 {
		leaf = leaf.ChildAt(tr.childFor(leaf, low))
		tr.nodes.Pointer("cur", leaf)
	}
	tr.t.Note("Now read along the leaves, following their links, until a key is greater than " + strconv.Itoa(high))
	past := false
	for {
		i := 0
		for i < leaf.KeyCount() && !past {
			key := leaf.Key(i)
			if key > high {
				past = true
			} else if key >= low {
				found.Append(key)
			}
			i++
		}
		leaf.Mark("visited")
		tr.scanned = append(tr.scanned, leaf)
		if past || leaf.Next() == nil {
			break
		}
		leaf = leaf.Next()
		tr.nodes.Pointer("cur", leaf)
	}
	tr.nodes.Drop("cur")
}

// firstLeaf returns the leftmost leaf, untraced.
func (tr *tree) firstLeaf() *algoviz.Node {
	node := tr.root
	for node != nil && node.ChildCount() > 0 {
		node = node.ChildAt(0)
	}
	return node
}

// keys returns the keys in increasing order, read along the chain of leaves, untraced.
func (tr *tree) keys() []int {
	var keys []int
	for leaf := tr.firstLeaf(); leaf != nil; leaf = leaf.Next() {
		keys = append(keys, leaf.Keys()...)
	}
	return keys
}

// childFor returns the child of an internal node to follow for key: one past the last
// separator that is not greater.
func (tr *tree) childFor(node *algoviz.Node, key int) int {
	i := 0
	for i < node.KeyCount() && key >= node.Key(i) {
		i++
	}
	return i
}

// position returns the position in a leaf of the first key that is not less than key.
func (tr *tree) position(leaf *algoviz.Node, key int) int {
	i := 0
	for i < leaf.KeyCount() && leaf.Key(i) < key {
		i++
	}
	return i
}

// splitLeaf moves the upper half of a leaf to a new leaf and COPIES its first key up. It
// returns the node above.
func (tr *tree) splitLeaf(leaf *algoviz.Node, path *[]*algoviz.Node, slots *[]int) *algoviz.Node {
	keys := leaf.Keys()
	middle := tr.order / 2
	tr.t.Note(strconv.Itoa(tr.order) + " keys are one too many for a leaf: " + strconv.Itoa(keys[middle]) +
		" and the keys after it move to a new leaf, and a copy of " + strconv.Itoa(keys[middle]) +
		" goes up as the separator")
	right := tr.nodes.CreateKeys(keys[middle:])
	above := tr.addAbove(leaf, keys[middle], right, path, slots)
	if leaf.Next() != nil {
		right.SetNext(leaf.Next())
	}
	leaf.SetNext(right) // the new leaf takes its place in the chain
	leaf.SetKeys(keys[:middle])
	return above
}

// splitInternal MOVES the middle separator of an internal node up and those after it to a new
// node. It returns the node above.
func (tr *tree) splitInternal(node *algoviz.Node, path *[]*algoviz.Node, slots *[]int) *algoviz.Node {
	keys := node.Keys()
	children := node.Children()
	middle := tr.order / 2
	tr.t.Note(strconv.Itoa(tr.order) + " separators are one too many: " + strconv.Itoa(keys[middle]) +
		" moves up, and the separators after it move to a new node")
	right := tr.nodes.CreateKeys(keys[middle+1:])
	above := tr.addAbove(node, keys[middle], right, path, slots)
	right.SetChildren(children[middle+1:])
	node.SetChildren(children[:middle+1])
	node.SetKeys(keys[:middle])
	return above
}

// addAbove puts separator and the new node right into the parent of node, just after it. It
// returns the parent.
func (tr *tree) addAbove(node *algoviz.Node, separator int, right *algoviz.Node, path *[]*algoviz.Node, slots *[]int) *algoviz.Node {
	if len(*path) == 0 {
		// The root itself was split: the tree grows a level, at the top.
		above := tr.nodes.CreateKeys([]int{separator})
		above.SetChildren([]*algoviz.Node{node, right})
		tr.root = above
		tr.nodes.Pointer("root", tr.root)
		return above
	}
	above := (*path)[len(*path)-1]
	*path = (*path)[:len(*path)-1]
	slot := (*slots)[len(*slots)-1]
	*slots = (*slots)[:len(*slots)-1]
	aboveKeys := slices.Insert(above.Keys(), slot, separator)
	above.SetKeys(aboveKeys)
	aboveChildren := slices.Insert(above.Children(), slot+1, right)
	above.SetChildren(aboveChildren)
	return above
}

// clearScan removes the marks the last range scan left on the leaves it read.
func (tr *tree) clearScan() {
	for _, leaf := range tr.scanned {
		leaf.Mark("idle")
	}
	tr.scanned = tr.scanned[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	order := input.Get("order").Int()
	tr := newTree(t, order)
	t.Set("order", order)
	for _, operation := range input.Get("operations").Items() {
		first := operation.At(1).Int()
		switch operation.At(0).Str() {
		case "insert":
			tr.insert(first)
		case "contains":
			tr.contains(first)
		case "range":
			last := operation.At(2).Int()
			found := t.List("keys " + strconv.Itoa(first) + ".." + strconv.Itoa(last))
			tr.rangeScan(first, last, found)
		}
	}
}
