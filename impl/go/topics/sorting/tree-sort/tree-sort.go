// Tree sort: insert every value into a binary search tree, then read the tree back in order.
package treesort

import "algoviz"

func sort(a *algoviz.Array, t *algoviz.Tracer) {
	nodes := t.Nodes("tree", "tree")
	t.Note("Insert each value into a binary search tree: smaller to the left, equal or larger to the right")
	var root *algoviz.Node
	for i := 0; i < a.Len(); i++ {
		a.Pointer("next", i)
		value := a.Get(i)
		root = insert(nodes, root, value)
		a.Mark(i, "visited")
	}
	a.Pointer("next", -1)
	t.Note("Walk the tree in order (left subtree, node, right subtree) and write each value back")
	writeInOrder(a, nodes, root, 0)
	if root != nil {
		nodes.Drop("cur")
	}
}

// insert adds value below root, as a new leaf. Equal values go right, so the sort is stable. It returns the root.
func insert(nodes *algoviz.Nodes, root *algoviz.Node, value int) *algoviz.Node {
	if root == nil {
		root = nodes.Create(value)
		nodes.Pointer("root", root)
		return root
	}
	cur := root
	for {
		nodes.Pointer("cur", cur)
		if value < cur.Value() {
			if cur.Left() == nil {
				cur.SetLeft(nodes.Create(value))
				break
			}
			cur = cur.Left()
		} else {
			if cur.Right() == nil {
				cur.SetRight(nodes.Create(value))
				break
			}
			cur = cur.Right()
		}
	}
	nodes.Drop("cur")
	return root
}

// writeInOrder writes the subtree's values into a from position k, smallest first. It returns the next free
// position.
func writeInOrder(a *algoviz.Array, nodes *algoviz.Nodes, node *algoviz.Node, k int) int {
	if node == nil {
		return k
	}
	k = writeInOrder(a, nodes, node.Left(), k)
	nodes.Pointer("cur", node)
	value := node.Value()
	a.Set(k, value)
	a.Mark(k, "done")
	node.Mark("done")
	return writeInOrder(a, nodes, node.Right(), k+1)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sort(t.Array("a", input.Get("values").Ints()), t)
}
