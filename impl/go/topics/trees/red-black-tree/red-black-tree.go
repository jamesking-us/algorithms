// A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations.
package redblacktree

import (
	"strconv"

	"algoviz"
)

// tree holds keys in a binary search tree that obeys the red-black rules.
//
//  1. Every node is red or black, and the root is black.
//  2. A red node never has a red child.
//  3. Every path from the root down to an empty place passes the same number of black nodes.
type tree struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	root  *algoviz.Node
	red   []bool // the colour of each node, by node id
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{t: t, nodes: t.Nodes("tree", "tree")}
}

// insert adds a key and repairs the colours. It returns false if the key was already there.
func (tr *tree) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.create(key)
		tr.nodes.Pointer("root", tr.root)
		tr.paint(tr.root, "black")
		return true
	}
	// Walk down as in any binary search tree, remembering the path.
	var path []*algoviz.Node
	cur := tr.root
	var node *algoviz.Node
	for {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			tr.nodes.Drop("cur")
			return false
		}
		path = append(path, cur)
		if key < here {
			if cur.Left() == nil {
				node = tr.create(key)
				cur.SetLeft(node)
				break
			}
			cur = cur.Left()
		} else {
			if cur.Right() == nil {
				node = tr.create(key)
				cur.SetRight(node)
				break
			}
			cur = cur.Right()
		}
	}
	tr.nodes.Drop("cur")
	tr.repair(node, path)
	return true
}

// contains reports whether the key is in the tree. The same search as in any binary search
// tree; colours play no part.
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

// isRed reports whether a node is red. An empty place counts as black.
func (tr *tree) isRed(node *algoviz.Node) bool { return node != nil && tr.red[node.ID()] }

func name(node *algoviz.Node) string { return strconv.Itoa(node.Peek()) }

// repair: node is red. While its parent is red too, push the problem up or rotate it away.
func (tr *tree) repair(node *algoviz.Node, path []*algoviz.Node) {
	for len(path) > 0 && tr.isRed(path[len(path)-1]) {
		parent := path[len(path)-1]
		path = path[:len(path)-1]
		grandparent := path[len(path)-1] // exists and is black: a red parent is never the root
		path = path[:len(path)-1]
		onLeft := grandparent.Left() == parent
		uncle := grandparent.Left()
		if onLeft {
			uncle = grandparent.Right()
		}
		if tr.isRed(uncle) {
			tr.t.Note(name(node) + " and its parent " + name(parent) + " are both red, and the uncle " + name(uncle) +
				" is red: recolour and move up")
			tr.paint(parent, "black")
			tr.paint(uncle, "black")
			tr.paint(grandparent, "red")
			node = grandparent
			continue
		}
		var top *algoviz.Node
		if onLeft {
			if parent.Right() == node {
				tr.t.Note(name(node) + " and its parent " + name(parent) + " are both red, the uncle is black, and " +
					name(node) + " is on the inside: rotate left at " + name(parent) + " first")
				lifted := tr.rotateLeft(parent)
				grandparent.SetLeft(lifted)
				parent = node
			}
			tr.t.Note("Rotate right at " + name(grandparent) + " and swap the colours of " + name(parent) + " and " +
				name(grandparent))
			top = tr.rotateRight(grandparent)
		} else {
			if parent.Left() == node {
				tr.t.Note(name(node) + " and its parent " + name(parent) + " are both red, the uncle is black, and " +
					name(node) + " is on the inside: rotate right at " + name(parent) + " first")
				lifted := tr.rotateRight(parent)
				grandparent.SetRight(lifted)
				parent = node
			}
			tr.t.Note("Rotate left at " + name(grandparent) + " and swap the colours of " + name(parent) + " and " +
				name(grandparent))
			top = tr.rotateLeft(grandparent)
		}
		// A rotation put another node on top of this subtree: tell whoever points to it.
		if len(path) == 0 {
			tr.root = top
			tr.nodes.Pointer("root", tr.root)
		} else if path[len(path)-1].Left() == grandparent {
			path[len(path)-1].SetLeft(top)
		} else {
			path[len(path)-1].SetRight(top)
		}
		tr.paint(parent, "black")
		tr.paint(grandparent, "red")
		return
	}
	if len(path) == 0 && tr.isRed(node) {
		tr.t.Note(name(node) + " is the root: colour it black")
		tr.paint(node, "black")
	}
}

// rotateRight lifts the left child above node. The caller links the returned node in its place.
func (tr *tree) rotateRight(node *algoviz.Node) *algoviz.Node {
	pivot := node.Left()
	node.SetLeft(pivot.Right()) // the keys between the two change sides
	pivot.SetRight(node)
	return pivot
}

// rotateLeft lifts the right child above node. The caller links the returned node in its place.
func (tr *tree) rotateLeft(node *algoviz.Node) *algoviz.Node {
	pivot := node.Right()
	node.SetRight(pivot.Left()) // the keys between the two change sides
	pivot.SetLeft(node)
	return pivot
}

// create makes a new leaf. It is red, which leaves the count of black nodes on every path as it was.
func (tr *tree) create(key int) *algoviz.Node {
	tr.red = append(tr.red, true)
	node := tr.nodes.Create(key)
	node.Colour("red")
	return node
}

func (tr *tree) paint(node *algoviz.Node, colour string) {
	tr.red[node.ID()] = colour == "red"
	node.Colour(colour)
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
