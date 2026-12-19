// A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth.
package twothreetree

import (
	"slices"
	"strconv"

	"algoviz"
)

// tree holds keys in a 2-3 tree.
//
// A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys and
// three children. Child i holds the keys between key i - 1 and key i. A new key goes into a
// leaf. A leaf that then holds three keys is a 4-node, which is not allowed: it splits into
// two 2-nodes and pushes its middle key up into its parent, which may split in turn. Only a
// split of the root makes the tree taller, by one level at the top.
type tree struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	root   *algoviz.Node
	height int
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{t: t, nodes: t.Nodes("tree", "tree")}
}

// contains reports whether the key is in the tree. One node on each level is read.
func (tr *tree) contains(key int) bool {
	node := tr.root
	found := false
	for node != nil && !found {
		tr.nodes.Pointer("cur", node)
		i := tr.find(node, key)
		if i < node.KeyCount() && node.PeekKey(i) == key {
			found = true
		} else if node.ChildCount() == 0 {
			node = nil
		} else {
			node = node.ChildAt(i)
		}
	}
	tr.nodes.Drop("cur")
	return found
}

// insert adds a key to the leaf where its search ends, then splits any 4-node on the way back
// up. False if it was there.
func (tr *tree) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.nodes.CreateKeys([]int{key})
		tr.nodes.Pointer("root", tr.root)
		tr.grow()
		return true
	}
	// Walk down to a leaf, remembering the nodes passed.
	var path []*algoviz.Node
	node := tr.root
	i := 0
	for {
		tr.nodes.Pointer("cur", node)
		i = tr.find(node, key)
		if i < node.KeyCount() && node.PeekKey(i) == key {
			tr.nodes.Drop("cur")
			return false
		}
		if node.ChildCount() == 0 {
			break
		}
		path = append(path, node)
		node = node.ChildAt(i)
	}
	keys := slices.Insert(node.Keys(), i, key)
	node.SetKeys(keys)
	tr.nodes.Drop("cur")

	for node.KeyCount() == 3 {
		node = tr.split(node, &path)
	}
	return true
}

// find returns the position in node of the first key that is not less than key: which child
// to follow.
func (tr *tree) find(node *algoviz.Node, key int) int {
	i := 0
	for i < node.KeyCount() && node.Key(i) < key {
		i++
	}
	return i
}

// split splits the 4-node node into two 2-nodes and pushes its middle key up. It returns the
// node above.
func (tr *tree) split(node *algoviz.Node, path *[]*algoviz.Node) *algoviz.Node {
	small := node.PeekKey(0)
	middle := node.PeekKey(1)
	large := node.PeekKey(2)
	children := node.Children()
	tr.t.Note("[" + strconv.Itoa(small) + ", " + strconv.Itoa(middle) + ", " + strconv.Itoa(large) +
		"] is a 4-node: push " + strconv.Itoa(middle) + " up, keep " + strconv.Itoa(small) + " and " +
		strconv.Itoa(large) + " as two 2-nodes")
	right := tr.nodes.CreateKeys([]int{large})
	var above *algoviz.Node
	if len(*path) == 0 {
		// The root itself split: a new root above it, and every leaf is one level deeper.
		above = tr.nodes.CreateKeys([]int{middle})
		above.SetChildren([]*algoviz.Node{node, right})
		tr.root = above
		tr.nodes.Pointer("root", tr.root)
		tr.grow()
	} else {
		above = (*path)[len(*path)-1]
		*path = (*path)[:len(*path)-1]
		aboveChildren := above.Children()
		slot := slices.Index(aboveChildren, node)
		aboveKeys := slices.Insert(above.Keys(), slot, middle)
		above.SetKeys(aboveKeys)
		aboveChildren = slices.Insert(aboveChildren, slot+1, right)
		above.SetChildren(aboveChildren)
	}
	if len(children) > 0 {
		right.SetChildren([]*algoviz.Node{children[2], children[3]})
		node.SetChildren([]*algoviz.Node{children[0], children[1]})
	}
	node.SetKeys([]int{small})
	return above
}

func (tr *tree) grow() {
	tr.height++
	tr.t.Set("height", tr.height)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t)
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
