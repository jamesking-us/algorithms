// A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack.
package cartesiantree

import "algoviz"

// tree is the Cartesian tree of an array of integers.
//
// The root holds the smallest value. The values to its left in the array form its left
// subtree and those to its right its right subtree, built the same way. So the tree is a
// min-heap by value and, by position, a search tree: an in-order walk reads the array. Node i
// stands for position i (nodes are created in order, so a node's id is its position).
type tree struct {
	t      *algoviz.Tracer
	values *algoviz.Array
	nodes  *algoviz.Nodes
	stack  *algoviz.Stack[int]
	at     []*algoviz.Node // the node for each position
	root   *algoviz.Node
	marked []*algoviz.Node // nodes the last query marked
}

func newTree(t *algoviz.Tracer, values []int) *tree {
	tr := &tree{t: t}
	tr.values = t.Array("values", values)
	tr.nodes = t.Nodes("tree", "tree")
	tr.stack = t.Stack("stack")
	t.Legend("frontier", "On the stack")
	tr.build()
	return tr
}

// rangeMin returns the minimum of values[lo..hi]. It is the first node on the way down from
// the root whose position lies in the range.
func (tr *tree) rangeMin(lo, hi int) int {
	for _, node := range tr.marked {
		node.Mark("done")
	}
	tr.marked = tr.marked[:0]
	tr.values.Range("query", lo, hi)
	node := tr.root
	position := node.ID()
	for position < lo || position > hi {
		tr.nodes.Pointer("cur", node)
		node.Mark("rejected")
		tr.marked = append(tr.marked, node)
		// the whole range lies on one side
		if position < lo {
			node = node.Right()
		} else {
			node = node.Left()
		}
		position = node.ID()
	}
	tr.nodes.Pointer("cur", node)
	smallest := node.Value()
	node.Mark("path")
	tr.marked = append(tr.marked, node)
	tr.t.Set("min", smallest)
	tr.nodes.Drop("cur")
	return smallest
}

// build adds the values from left to right. The stack holds the right spine: the nodes that
// can still gain a right child.
func (tr *tree) build() {
	for i := 0; i < tr.values.Len(); i++ {
		tr.values.Pointer("i", i)
		value := tr.values.Get(i)
		node := tr.nodes.Create(value)
		tr.at = append(tr.at, node)
		// Every spine node with a larger value belongs below the new node: pop them.
		last := -1 // the last position popped: the top of the new node's left subtree
		for !tr.stack.Empty() && tr.values.Less(i, tr.stack.Top()) {
			last = tr.stack.Pop()
			tr.at[last].Mark("done") // off the spine: its subtree is final
		}
		if tr.stack.Empty() {
			tr.root = node // smaller than everything so far
			tr.nodes.Pointer("root", node)
		} else {
			tr.at[tr.stack.Top()].SetRight(node)
		}
		if last >= 0 {
			node.SetLeft(tr.at[last])
		}
		tr.stack.Push(i)
		node.Mark("frontier")
	}
	tr.values.Pointer("i", -1)
	tr.t.Note("Every value is in. The nodes left on the stack are the right spine, from the root down")
	for !tr.stack.Empty() {
		position := tr.stack.Pop()
		tr.at[position].Mark("done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t, input.Get("values").Ints())
	for _, query := range input.Get("queries").Items() {
		tr.rangeMin(query.At(0).Int(), query.At(1).Int())
	}
}
