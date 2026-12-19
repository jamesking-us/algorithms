// An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split.
package aatree

import (
	"strconv"

	"algoviz"
)

// tree holds keys in a binary search tree that obeys Andersson's level rules.
//
//  1. A leaf has level 1.
//  2. A left child has a level one less than its parent's.
//  3. A right child has the same level as its parent or one less; a right grandchild has a
//     smaller level than its grandparent.
//  4. A node above level 1 has two children.
//
// A right child on its parent's level is a horizontal link: the two nodes together are a
// 3-node of a 2-3 tree. Drawn red, such children make the tree a red-black tree in which only
// right children may be red.
type tree struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	root  *algoviz.Node
	level []int  // the level of each node, by node id
	red   []bool // how each node is painted, by node id
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{t: t, nodes: t.Nodes("tree", "tree")}
}

// insert adds a key as a new leaf, then skews and splits every node on the way back up. False
// if it was there.
func (tr *tree) insert(key int) bool {
	count := len(tr.level)
	top := tr.insertAt(tr.root, key)
	tr.nodes.Drop("cur")
	if top != tr.root {
		tr.root = top
		tr.nodes.Pointer("root", tr.root)
	}
	tr.paint(tr.root, 0)
	return len(tr.level) > count
}

// contains reports whether the key is in the tree. The search of any binary search tree;
// levels play no part.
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

// levelOf returns the level of a node. An empty place is level 0.
func (tr *tree) levelOf(node *algoviz.Node) int {
	if node == nil {
		return 0
	}
	return tr.level[node.ID()]
}

// insertAt inserts into the subtree under node, and returns the node now at the top of that subtree.
func (tr *tree) insertAt(node *algoviz.Node, key int) *algoviz.Node {
	if node == nil {
		return tr.create(key)
	}
	tr.nodes.Pointer("cur", node)
	here := node.Value()
	if key == here {
		return node
	}
	if key < here {
		child := tr.insertAt(node.Left(), key)
		if child != node.Left() {
			node.SetLeft(child)
		}
	} else {
		child := tr.insertAt(node.Right(), key)
		if child != node.Right() {
			node.SetRight(child)
		}
	}
	tr.nodes.Pointer("cur", node)
	node = tr.skew(node)
	node = tr.split(node)
	return node
}

// skew: a left child on its parent's level is a horizontal link pointing the wrong way: rotate right.
func (tr *tree) skew(node *algoviz.Node) *algoviz.Node {
	left := node.Left()
	if left == nil || tr.levelOf(left) != tr.levelOf(node) {
		return node
	}
	tr.t.Note("Skew: " + strconv.Itoa(left.Peek()) + " is a left child on the level of " +
		strconv.Itoa(node.Peek()) + ": rotate right")
	node.SetLeft(left.Right())
	left.SetRight(node)
	return left
}

// split: two horizontal links in a row make a 4-node: rotate left and lift the middle node a level.
func (tr *tree) split(node *algoviz.Node) *algoviz.Node {
	right := node.Right()
	if right == nil || tr.levelOf(right.Right()) != tr.levelOf(node) {
		return node
	}
	tr.t.Note("Split: " + strconv.Itoa(node.Peek()) + ", " + strconv.Itoa(right.Peek()) + " and " +
		strconv.Itoa(right.Right().Peek()) + " are on one level: rotate left and lift " +
		strconv.Itoa(right.Peek()))
	node.SetRight(right.Left())
	right.SetLeft(node)
	tr.level[right.ID()]++
	right.Note("L" + strconv.Itoa(tr.level[right.ID()]))
	return right
}

// create makes a new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red.
func (tr *tree) create(key int) *algoviz.Node {
	node := tr.nodes.Create(key)
	tr.level = append(tr.level, 1)
	tr.red = append(tr.red, true)
	node.Note("L1")
	node.Colour("red")
	return node
}

// paint paints red each node on the level of its parent, and black every other, where that
// has changed.
func (tr *tree) paint(node *algoviz.Node, above int) {
	if node == nil {
		return
	}
	id := node.ID()
	red := tr.level[id] == above
	if red != tr.red[id] {
		tr.red[id] = red
		if red {
			node.Colour("red")
		} else {
			node.Colour("black")
		}
	}
	tr.paint(node.Left(), tr.level[id])
	tr.paint(node.Right(), tr.level[id])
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
