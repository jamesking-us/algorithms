// A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes.
package btree

import (
	"slices"
	"strconv"

	"algoviz"
)

// tree holds keys in a B-tree of a given order: the most children a node may have.
//
// A node holds at most order - 1 keys in increasing order. A node that is not a leaf has one
// more child than it has keys: child i holds the keys that lie between key i - 1 and key i.
// Every leaf is at the same depth.
type tree struct {
	t     *algoviz.Tracer
	order int
	nodes *algoviz.Nodes
	root  *algoviz.Node
}

func newTree(t *algoviz.Tracer, order int) *tree {
	return &tree{t: t, order: order, nodes: t.Nodes("tree", "tree")}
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

// insert adds a key to the leaf where it belongs, then splits any node left too full. False if
// it was there.
func (tr *tree) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.nodes.CreateKeys([]int{key})
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	// Walk down to a leaf, remembering each node passed and the child taken from it.
	var path []*algoviz.Node
	var slots []int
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
		slots = append(slots, i)
		node = node.ChildAt(i)
	}
	keys := slices.Insert(node.Keys(), i, key)
	node.SetKeys(keys)
	tr.nodes.Drop("cur")

	// A node with order keys has one too many: split it, which may fill the node above.
	for node.KeyCount() == tr.order {
		node = tr.split(node, &path, &slots)
	}
	return true
}

// find returns the position in node of the first key that is not less than key.
func (tr *tree) find(node *algoviz.Node, key int) int {
	i := 0
	for i < node.KeyCount() && node.Key(i) < key {
		i++
	}
	return i
}

// split moves the middle key of node up and the keys after it to a new node. It returns the
// node above.
func (tr *tree) split(node *algoviz.Node, path *[]*algoviz.Node, slots *[]int) *algoviz.Node {
	keys := node.Keys()
	children := node.Children()
	middle := (tr.order - 1) / 2
	tr.t.Note(strconv.Itoa(tr.order) + " keys are one too many: move " + strconv.Itoa(keys[middle]) +
		" up and split the rest around it")
	right := tr.nodes.CreateKeys(keys[middle+1:])
	var above *algoviz.Node
	if len(*path) == 0 {
		// The root itself was split: the tree grows a level, at the top.
		above = tr.nodes.CreateKeys([]int{keys[middle]})
		above.SetChildren([]*algoviz.Node{node, right})
		tr.root = above
		tr.nodes.Pointer("root", tr.root)
	} else {
		above = (*path)[len(*path)-1]
		*path = (*path)[:len(*path)-1]
		slot := (*slots)[len(*slots)-1]
		*slots = (*slots)[:len(*slots)-1]
		aboveKeys := slices.Insert(above.Keys(), slot, keys[middle])
		above.SetKeys(aboveKeys)
		aboveChildren := slices.Insert(above.Children(), slot+1, right)
		above.SetChildren(aboveChildren)
	}
	if len(children) > 0 {
		right.SetChildren(children[middle+1:])
		node.SetChildren(children[:middle+1])
	}
	node.SetKeys(keys[:middle])
	return above
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	order := input.Get("order").Int()
	tr := newTree(t, order)
	t.Set("order", order)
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
