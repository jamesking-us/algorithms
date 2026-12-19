// An AVL tree: a binary search tree that rotates after every insert to stay balanced.
package avltree

import (
	"strconv"

	"algoviz"
)

type tree struct {
	t       *algoviz.Tracer
	nodes   *algoviz.Nodes
	root    *algoviz.Node
	heights []int // levels in the subtree under each node, by node id
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{t: t, nodes: t.Nodes("tree", "tree")}
}

// insert adds a key and restores the balance. It returns false if the key was already there.
func (tr *tree) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.create(key)
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	// Walk down as in any binary search tree, remembering the path.
	var path []*algoviz.Node
	cur := tr.root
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
				cur.SetLeft(tr.create(key))
				break
			}
			cur = cur.Left()
		} else {
			if cur.Right() == nil {
				cur.SetRight(tr.create(key))
				break
			}
			cur = cur.Right()
		}
	}
	tr.nodes.Drop("cur")

	// Walk back up the path: only these nodes have a subtree that grew.
	for len(path) > 0 {
		node := path[len(path)-1]
		path = path[:len(path)-1]
		top := tr.rebalance(node)
		if top != node {
			// A rotation put another node on top of this subtree: tell whoever points to it.
			if len(path) == 0 {
				tr.root = top
				tr.nodes.Pointer("root", tr.root)
			} else if path[len(path)-1].Left() == node {
				path[len(path)-1].SetLeft(top)
			} else {
				path[len(path)-1].SetRight(top)
			}
			node.Mark("idle")
		}
	}
	return true
}

// contains reports whether the key is in the tree. The same search as in any binary search tree.
func (tr *tree) contains(key int) bool {
	if tr.root == nil {
		return false
	}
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

// height is the number of levels in the subtree under node; 0 for an empty subtree.
func (tr *tree) height(node *algoviz.Node) int {
	if node == nil {
		return 0
	}
	return tr.heights[node.ID()]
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

// rebalance rotates if one side of node is two levels taller. It returns the top of the subtree.
func (tr *tree) rebalance(node *algoviz.Node) *algoviz.Node {
	tr.updateHeight(node)
	balance := tr.height(node.Left()) - tr.height(node.Right())
	if balance > 1 {
		node.Mark("active")
		child := node.Left()
		if tr.height(child.Left()) >= tr.height(child.Right()) {
			tr.t.Note("Left-left case: rotate right at " + strconv.Itoa(node.Peek()))
		} else {
			tr.t.Note("Left-right case: rotate left at " + strconv.Itoa(child.Peek()) + ", then right at " +
				strconv.Itoa(node.Peek()))
			child = tr.rotateLeft(child)
			node.SetLeft(child)
		}
		return tr.rotateRight(node)
	}
	if balance < -1 {
		node.Mark("active")
		child := node.Right()
		if tr.height(child.Right()) >= tr.height(child.Left()) {
			tr.t.Note("Right-right case: rotate left at " + strconv.Itoa(node.Peek()))
		} else {
			tr.t.Note("Right-left case: rotate right at " + strconv.Itoa(child.Peek()) + ", then left at " +
				strconv.Itoa(node.Peek()))
			child = tr.rotateRight(child)
			node.SetRight(child)
		}
		return tr.rotateLeft(node)
	}
	return node
}

// rotateRight lifts the left child above node. The caller links the returned node in its place.
func (tr *tree) rotateRight(node *algoviz.Node) *algoviz.Node {
	pivot := node.Left()
	node.SetLeft(pivot.Right()) // the keys between the two change sides
	pivot.SetRight(node)
	tr.updateHeight(node)
	tr.updateHeight(pivot)
	return pivot
}

// rotateLeft lifts the right child above node. The caller links the returned node in its place.
func (tr *tree) rotateLeft(node *algoviz.Node) *algoviz.Node {
	pivot := node.Right()
	node.SetRight(pivot.Left()) // the keys between the two change sides
	pivot.SetLeft(node)
	tr.updateHeight(node)
	tr.updateHeight(pivot)
	return pivot
}

// create makes a new leaf. Its subtree is one level tall.
func (tr *tree) create(key int) *algoviz.Node {
	tr.heights = append(tr.heights, 1)
	node := tr.nodes.Create(key)
	node.Note("h=1")
	return node
}

func (tr *tree) updateHeight(node *algoviz.Node) {
	updated := 1 + max(tr.height(node.Left()), tr.height(node.Right()))
	if updated != tr.heights[node.ID()] {
		tr.heights[node.ID()] = updated
		node.Note("h=" + strconv.Itoa(updated))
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
		}
	}
}
