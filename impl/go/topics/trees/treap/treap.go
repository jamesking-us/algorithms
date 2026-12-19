// A treap: a binary search tree by key that is at the same time a heap by random priority.
package treap

import (
	"strconv"

	"algoviz"
)

const priorityBound = 100 // priorities are drawn below this: small enough to read beside a node

// treap holds keys in a binary search tree in which every node also has a random priority.
//
// Two orders hold at once. By key it is a search tree: smaller keys to the left, larger to the
// right. By priority it is a heap: no node has a higher priority than its parent. The keys and
// priorities together fix the shape, whatever order the keys arrive in.
type treap struct {
	t          *algoviz.Tracer
	prng       *algoviz.Prng
	nodes      *algoviz.Nodes
	root       *algoviz.Node
	priorities []int // the priority of each node, by node id
}

func newTreap(t *algoviz.Tracer, prng *algoviz.Prng) *treap {
	return &treap{t: t, prng: prng, nodes: t.Nodes("tree", "tree")}
}

// insert adds a key as a leaf, then rotates it up while it outranks its parent. False if it
// was there.
func (tr *treap) insert(key int) bool {
	if tr.root == nil {
		tr.root = tr.create(key)
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	// Walk down as in any binary search tree, remembering the path.
	var path []*algoviz.Node
	cur := tr.root
	for cur != nil {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			tr.nodes.Drop("cur")
			return false
		}
		path = append(path, cur)
		if key < here {
			cur = cur.Left()
		} else {
			cur = cur.Right()
		}
	}
	node := tr.create(key)
	if key < path[len(path)-1].Peek() {
		path[len(path)-1].SetLeft(node)
	} else {
		path[len(path)-1].SetRight(node)
	}
	tr.nodes.Pointer("cur", node)

	// The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
	for len(path) > 0 && tr.priority(node) > tr.priority(path[len(path)-1]) {
		parent := path[len(path)-1]
		path = path[:len(path)-1]
		side := "left"
		if parent.Left() == node {
			side = "right"
		}
		tr.t.Note(strconv.Itoa(node.Peek()) + " has priority " + strconv.Itoa(tr.priority(node)) + ", higher than " +
			strconv.Itoa(tr.priority(parent)) + " of its parent " + strconv.Itoa(parent.Peek()) + ": rotate " +
			side + " at " + strconv.Itoa(parent.Peek()))
		var above *algoviz.Node
		if len(path) > 0 {
			above = path[len(path)-1]
		}
		tr.rotateUp(node, parent, above)
	}
	tr.nodes.Drop("cur")
	return true
}

// remove rotates the key's node down until it is a leaf, then cuts it off. False if it was
// not there.
func (tr *treap) remove(key int) bool {
	if tr.root == nil {
		return false
	}
	var parent *algoviz.Node
	node := tr.root
	for node != nil {
		tr.nodes.Pointer("cur", node)
		here := node.Value()
		if key == here {
			break
		}
		parent = node
		if key < here {
			node = node.Left()
		} else {
			node = node.Right()
		}
	}
	if node == nil {
		tr.nodes.Drop("cur")
		return false
	}

	// Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
	for node.Left() != nil || node.Right() != nil {
		var child *algoviz.Node
		if node.Right() == nil {
			child = node.Left()
			tr.t.Note("Remove " + strconv.Itoa(key) + ": lift " + strconv.Itoa(child.Peek()) + ", its only child")
		} else if node.Left() == nil {
			child = node.Right()
			tr.t.Note("Remove " + strconv.Itoa(key) + ": lift " + strconv.Itoa(child.Peek()) + ", its only child")
		} else {
			if tr.priority(node.Left()) >= tr.priority(node.Right()) {
				child = node.Left()
			} else {
				child = node.Right()
			}
			tr.t.Note("Remove " + strconv.Itoa(key) + ": lift " + strconv.Itoa(child.Peek()) +
				", the child with the higher priority (" + strconv.Itoa(tr.priority(node.Left())) + " on the left, " +
				strconv.Itoa(tr.priority(node.Right())) + " on the right)")
		}
		tr.rotateUp(child, node, parent)
		parent = child
	}
	if parent == nil {
		tr.root = nil
		tr.nodes.Pointer("root", tr.root)
	} else if parent.Left() == node {
		parent.SetLeft(nil)
	} else {
		parent.SetRight(nil)
	}
	tr.nodes.Drop("cur")
	tr.nodes.Free(node)
	return true
}

// contains reports whether the key is in the tree. The same search as in any binary search tree.
func (tr *treap) contains(key int) bool {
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

func (tr *treap) priority(node *algoviz.Node) int { return tr.priorities[node.ID()] }

// height is the number of levels in the tree, untraced.
func (tr *treap) height() int {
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
func (tr *treap) keys() []int {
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

// rotateUp rotates node over its parent, then hangs it where the parent was: under above, or
// as the root.
func (tr *treap) rotateUp(node, parent, above *algoviz.Node) {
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

// create makes a new node with the next random priority, shown beside it.
func (tr *treap) create(key int) *algoviz.Node {
	priority := tr.prng.NextInt(priorityBound)
	tr.priorities = append(tr.priorities, priority)
	node := tr.nodes.Create(key)
	node.Note("p=" + strconv.Itoa(priority))
	return node
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	tr := newTreap(t, prng)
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
