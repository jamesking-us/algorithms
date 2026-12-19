// A binary search tree: smaller keys to the left of every node, larger keys to the right.
package binarysearchtree

import "algoviz"

type tree struct {
	nodes *algoviz.Nodes
	root  *algoviz.Node
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{nodes: t.Nodes("tree", "tree")}
}

// insert adds a key. It returns false if the key was already there.
func (tr *tree) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.nodes.Create(key)
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	cur := tr.root
	for {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			tr.nodes.Drop("cur")
			return false
		}
		if key < here {
			if cur.Left() == nil {
				cur.SetLeft(tr.nodes.Create(key))
				break
			}
			cur = cur.Left()
		} else {
			if cur.Right() == nil {
				cur.SetRight(tr.nodes.Create(key))
				break
			}
			cur = cur.Right()
		}
	}
	tr.nodes.Drop("cur")
	return true
}

// contains reports whether the key is in the tree. Each comparison discards one whole subtree.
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

// remove removes a key. It returns false if the key was not there.
func (tr *tree) remove(key int) bool {
	var parent *algoviz.Node
	cur := tr.root
	for cur != nil {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			break
		}
		parent = cur
		if key < here {
			cur = cur.Left()
		} else {
			cur = cur.Right()
		}
	}
	if cur == nil {
		tr.nodes.Drop("cur")
		return false
	}

	if cur.Left() != nil && cur.Right() != nil {
		// Two children: copy up the next larger key, then remove the node it came from.
		parent = cur
		successor := cur.Right()
		tr.nodes.Pointer("successor", successor)
		for successor.Left() != nil {
			parent = successor
			successor = successor.Left()
			tr.nodes.Pointer("successor", successor)
		}
		moved := successor.Value()
		cur.SetValue(moved)
		cur = successor
		tr.nodes.Drop("successor")
		tr.nodes.Pointer("cur", cur)
	}

	// Now cur has at most one child, which takes its place.
	child := cur.Left()
	if child == nil {
		child = cur.Right()
	}
	if parent == nil {
		tr.root = child
		tr.nodes.Pointer("root", tr.root)
	} else if parent.Left() == cur {
		parent.SetLeft(child)
	} else {
		parent.SetRight(child)
	}
	tr.nodes.Drop("cur")
	tr.nodes.Free(cur)
	return true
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
	}
}
