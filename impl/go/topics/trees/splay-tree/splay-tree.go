// A splay tree: a binary search tree that rotates every key it touches up to the root.
package splaytree

import (
	"strconv"

	"algoviz"
)

// tree holds keys in a binary search tree with no balance information at all.
//
// Every operation ends by splaying: the node it reached is rotated to the root, two levels at
// a time. Keys used recently are therefore near the top, and a long path gets about half as
// long each time it is walked.
type tree struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	root  *algoviz.Node
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{t: t, nodes: t.Nodes("tree", "tree")}
}

// contains reports whether the key is in the tree. Either way, the last node on the walk
// becomes the root.
func (tr *tree) contains(key int) bool {
	if tr.root == nil {
		return false
	}
	path := tr.descend(key)
	found := path[len(path)-1].Peek() == key
	if !found {
		tr.t.Note(strconv.Itoa(key) + " is not in the tree: splay the last node on the way, " +
			strconv.Itoa(path[len(path)-1].Peek()))
	}
	tr.splay(path, 0)
	return found
}

// insert adds a key as a leaf and splays it to the root. It returns false if the key was
// already there.
func (tr *tree) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.nodes.Create(key)
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	path := tr.descend(key)
	last := path[len(path)-1]
	added := last.Peek() != key
	if added {
		node := tr.nodes.Create(key)
		if key < last.Peek() {
			last.SetLeft(node)
		} else {
			last.SetRight(node)
		}
		path = append(path, node)
		tr.nodes.Pointer("cur", node)
	}
	tr.splay(path, 0)
	return added
}

// remove splays the key to the root, cuts the root out and joins its two subtrees. False if it
// was not there.
func (tr *tree) remove(key int) bool {
	if tr.root == nil {
		return false
	}
	path := tr.descend(key)
	found := path[len(path)-1].Peek() == key
	if !found {
		tr.t.Note(strconv.Itoa(key) + " is not in the tree: splay the last node on the way, " +
			strconv.Itoa(path[len(path)-1].Peek()))
	}
	tr.splay(path, 0)
	if !found {
		return false
	}
	old := tr.root
	if old.Left() == nil {
		tr.t.Note("Remove the root " + strconv.Itoa(key) + ": nothing is smaller, so its right subtree is the whole tree")
		tr.root = old.Right()
	} else {
		tr.t.Note("Remove the root " + strconv.Itoa(key) +
			": splay the largest smaller key to the top of the left subtree, then hang the right subtree from it")
		path = []*algoviz.Node{old}
		cur := old.Left()
		for cur != nil {
			tr.nodes.Pointer("cur", cur)
			path = append(path, cur)
			cur = cur.Right()
		}
		tr.splay(path, 1)
		top := old.Left() // the largest key on the left: it has no right child
		if old.Right() != nil {
			top.SetRight(old.Right())
		}
		tr.root = top
	}
	tr.nodes.Pointer("root", tr.root)
	tr.nodes.Free(old)
	return true
}

// height is the number of levels in the tree, untraced.
func (tr *tree) height() int {
	type entry struct {
		node  *algoviz.Node
		level int
	}
	tallest := 0
	var stack []entry
	if tr.root != nil {
		stack = append(stack, entry{tr.root, 1})
	}
	for len(stack) > 0 {
		e := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		tallest = max(tallest, e.level)
		for _, child := range []*algoviz.Node{e.node.Left(), e.node.Right()} {
			if child != nil {
				stack = append(stack, entry{child, e.level + 1})
			}
		}
	}
	return tallest
}

// keys returns the keys in increasing order, untraced.
func (tr *tree) keys() []int {
	var keys []int
	var stack []*algoviz.Node
	node := tr.root
	for len(stack) > 0 || node != nil {
		for node != nil {
			stack = append(stack, node)
			node = node.Left()
		}
		node = stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		keys = append(keys, node.Peek())
		node = node.Right()
	}
	return keys
}

// descend walks down towards the key. The path ends at its node, or at the last node before
// the walk fell off.
func (tr *tree) descend(key int) []*algoviz.Node {
	var path []*algoviz.Node
	cur := tr.root
	for cur != nil {
		tr.nodes.Pointer("cur", cur)
		path = append(path, cur)
		here := cur.Value()
		if key == here {
			break
		}
		if key < here {
			cur = cur.Left()
		} else {
			cur = cur.Right()
		}
	}
	tr.t.Set("depth", len(path)-1)
	return path
}

func side(left bool) string {
	if left {
		return "left"
	}
	return "right"
}

// splay rotates the last node of the path up until only the first keep nodes of the path are
// above it.
func (tr *tree) splay(path []*algoviz.Node, keep int) {
	node := path[len(path)-1]
	path = path[:len(path)-1]
	for len(path) > keep {
		parent := path[len(path)-1]
		path = path[:len(path)-1]
		if len(path) == keep {
			rotation := side(parent.Left() != node)
			tr.t.Note("Zig: " + strconv.Itoa(node.Peek()) + " is one level below the top: a single rotation, " + rotation +
				" at " + strconv.Itoa(parent.Peek()))
			var above *algoviz.Node
			if len(path) > 0 {
				above = path[len(path)-1]
			}
			tr.rotateUp(node, parent, above)
			break
		}
		grand := path[len(path)-1]
		path = path[:len(path)-1]
		var above *algoviz.Node
		if len(path) > 0 {
			above = path[len(path)-1]
		}
		nodeIsLeft := parent.Left() == node
		parentIsLeft := grand.Left() == parent
		if nodeIsLeft == parentIsLeft {
			rotation := side(!nodeIsLeft)
			tr.t.Note("Zig-zig: " + strconv.Itoa(node.Peek()) + " and its parent " + strconv.Itoa(parent.Peek()) +
				" are both " + side(nodeIsLeft) + " children: rotate " + rotation + " at " +
				strconv.Itoa(grand.Peek()) + ", then " + rotation + " at " + strconv.Itoa(parent.Peek()))
			tr.rotateUp(parent, grand, above)
			tr.rotateUp(node, parent, above)
		} else {
			first := side(!nodeIsLeft)
			second := side(nodeIsLeft)
			tr.t.Note("Zig-zag: " + strconv.Itoa(node.Peek()) + " is a " + side(nodeIsLeft) +
				" child and its parent " + strconv.Itoa(parent.Peek()) + " a " + side(parentIsLeft) +
				" child: rotate " + first + " at " + strconv.Itoa(parent.Peek()) + ", then " + second + " at " +
				strconv.Itoa(grand.Peek()))
			tr.rotateUp(node, parent, grand)
			tr.rotateUp(node, grand, above)
		}
	}
	tr.nodes.Drop("cur")
}

// rotateUp rotates node over its parent, then hangs it where the parent was: under above, or
// as the root.
func (tr *tree) rotateUp(node, parent, above *algoviz.Node) {
	if parent.Left() == node {
		parent.SetLeft(node.Right()) // the keys between the two change sides
		node.SetRight(parent)
	} else {
		parent.SetRight(node.Left()) // the keys between the two change sides
		node.SetLeft(parent)
	}
	if above == nil {
		tr.root = node
		tr.nodes.Pointer("root", tr.root)
	} else if above.Left() == parent {
		above.SetLeft(node)
	} else {
		above.SetRight(node)
	}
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
		case "remove":
			tr.remove(key)
		}
		t.Set("height", tr.height())
	}
}
