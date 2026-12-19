// Binary tree traversals: the four standard orders in which to visit every node of a tree.
package binarytreetraversals

import "algoviz"

type traversals struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	order *algoviz.List[int]
	root  *algoviz.Node
}

// newTraversals builds the tree from its level order, with null wherever a child is missing.
func newTraversals(t *algoviz.Tracer, values algoviz.JSON) *traversals {
	tr := &traversals{t: t, nodes: t.Nodes("tree", "tree"), order: t.List("order")}
	count := values.Len()
	if count == 0 || values.At(0).IsNull() {
		return tr
	}
	tr.root = tr.nodes.Create(values.At(0).Int())
	tr.nodes.Pointer("root", tr.root)
	parents := []*algoviz.Node{tr.root} // nodes whose children have not been read yet
	i := 1
	for i < count && len(parents) > 0 {
		parent := parents[0]
		parents = parents[1:]
		if !values.At(i).IsNull() {
			child := tr.nodes.Create(values.At(i).Int())
			parent.SetLeft(child)
			parents = append(parents, child)
		}
		i++
		if i < count && !values.At(i).IsNull() {
			child := tr.nodes.Create(values.At(i).Int())
			parent.SetRight(child)
			parents = append(parents, child)
		}
		i++
	}
	return tr
}

// visit writes the node's value to the output.
func (tr *traversals) visit(node *algoviz.Node) {
	value := node.Value()
	tr.order.Append(value)
	node.Mark("visited")
}

// preorder visits the node first, then everything to its left, then everything to its right.
func (tr *traversals) preorder(node *algoviz.Node) {
	if node == nil {
		return
	}
	tr.t.Enter("preorder", "node", node.Peek())
	node.Mark("active")
	tr.visit(node)
	tr.preorder(node.Left())
	tr.preorder(node.Right())
	tr.t.Exit()
}

// inorder visits everything to the left, then the node, then everything to its right.
func (tr *traversals) inorder(node *algoviz.Node) {
	if node == nil {
		return
	}
	tr.t.Enter("inorder", "node", node.Peek())
	node.Mark("active")
	tr.inorder(node.Left())
	tr.visit(node)
	tr.inorder(node.Right())
	tr.t.Exit()
}

// postorder visits everything to the left, then everything to the right, and the node last.
func (tr *traversals) postorder(node *algoviz.Node) {
	if node == nil {
		return
	}
	tr.t.Enter("postorder", "node", node.Peek())
	node.Mark("active")
	tr.postorder(node.Left())
	tr.postorder(node.Right())
	tr.visit(node)
	tr.t.Exit()
}

// levelorder visits level by level from the top, each level from left to right.
func (tr *traversals) levelorder() {
	if tr.root == nil {
		return
	}
	queue := tr.t.Queue("queue")        // shows the values of the waiting nodes
	waiting := []*algoviz.Node{tr.root} // the waiting nodes themselves, in the same order
	queue.Push(tr.root.Peek())
	tr.root.Mark("frontier")
	for len(waiting) > 0 {
		node := waiting[0]
		waiting = waiting[1:]
		queue.Pop()
		tr.visit(node)
		for _, child := range []*algoviz.Node{node.Left(), node.Right()} {
			if child != nil {
				waiting = append(waiting, child)
				queue.Push(child.Peek())
				child.Mark("frontier")
			}
		}
	}
}

// traverse runs one traversal by name and returns the values in the order they were visited.
func (tr *traversals) traverse(name string) []int {
	switch name {
	case "preorder":
		tr.t.Note("Pre-order: visit the node, then its left subtree, then its right subtree")
		tr.preorder(tr.root)
	case "inorder":
		tr.t.Note("In-order: visit the left subtree, then the node, then its right subtree")
		tr.inorder(tr.root)
	case "postorder":
		tr.t.Note("Post-order: visit the left subtree, then the right subtree, then the node")
		tr.postorder(tr.root)
	case "levelorder":
		tr.t.Note("Level order: visit the nodes in the order they join the queue")
		tr.levelorder()
	}
	return tr.order.Values()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tree := newTraversals(t, input.Get("tree"))
	tree.traverse(input.Get("traversal").Str())
}
