// A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed.
package pairingheap

import (
	"slices"
	"strconv"

	"algoviz"
)

// heap is a min-heap of distinct integers as one heap-ordered tree in which a node may have
// any number of children.
//
// Two trees meld in one comparison: the root with the larger key becomes the first child of
// the other. Insert and decrease-key are a meld each. Delete-min removes the root and must meld
// its children back into one tree, which it does in two passes: meld them in pairs from left
// to right, then meld the results from right to left. The tree hangs under the head H; while
// the root is being replaced, the trees waiting to be melded hang there side by side.
type heap struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	head   *algoviz.Node
	root   *algoviz.Node
	parent []*algoviz.Node       // by node number
	byKey  map[int]*algoviz.Node // to find the node an operation names
	size   int
}

func newHeap(t *algoviz.Tracer, nodes *algoviz.Nodes) *heap {
	h := &heap{t: t, nodes: nodes, head: nodes.Create(0, "H"), byKey: map[int]*algoviz.Node{}}
	h.parent = append(h.parent, nil) // the head's own entry
	return h
}

// insert: a new key is a tree of one node: meld it with the root.
func (h *heap) insert(key int) {
	node := h.nodes.Create(key)
	h.parent = append(h.parent, nil)
	h.byKey[key] = node
	if h.root == nil {
		h.setRoot(node)
	} else {
		h.head.SetChildren([]*algoviz.Node{h.root, node})
		h.setRoot(h.meld(h.root, node))
	}
	h.size++
	h.t.Set("size", h.size)
}

// decreaseKey lowers a key. Unless the node is the root, it is cut out with its subtree and
// melded with the root.
func (h *heap) decreaseKey(key, smaller int) {
	x := h.byKey[key]
	delete(h.byKey, key)
	h.byKey[smaller] = x
	x.SetValue(smaller)
	p := h.parent[x.ID()]
	if p == nil {
		return // the root only gets smaller: the order holds
	}
	h.t.Note("Cut " + strconv.Itoa(smaller) + " from its parent " + strconv.Itoa(p.Peek()) +
		" and meld it with the root")
	siblings := p.Children()
	at := slices.Index(siblings, x)
	siblings = slices.Delete(siblings, at, at+1)
	p.SetChildren(siblings)
	h.parent[x.ID()] = nil
	h.head.SetChildren([]*algoviz.Node{h.root, x})
	h.setRoot(h.meld(h.root, x))
}

// extractMin removes the root, then melds its children back into one tree in two passes.
func (h *heap) extractMin() (int, bool) {
	if h.root == nil {
		h.t.Note("The heap is empty: nothing to extract")
		return 0, false
	}
	top := h.root
	key := top.Peek()
	h.t.Set("extracted", key)
	delete(h.byKey, key)
	trees := top.Children()
	top.SetChildren(nil)
	h.head.SetChildren(trees)
	h.nodes.Free(top)
	for _, tree := range trees {
		h.parent[tree.ID()] = nil
	}
	h.size--
	h.t.Set("size", h.size)
	if len(trees) <= 1 {
		// nothing to pair
		if len(trees) == 0 {
			h.setRoot(nil)
		} else {
			h.setRoot(trees[0])
		}
		return key, true
	}

	// First pass, left to right: meld the first two trees, then the next two, and so on.
	h.t.Note("First pass: meld the " + strconv.Itoa(len(trees)) + " subtrees in pairs, from left to right")
	var paired []*algoviz.Node
	i := 0
	for i+1 < len(trees) {
		h.nodes.Pointer("a", trees[i])
		h.nodes.Pointer("b", trees[i+1])
		paired = append(paired, h.meld(trees[i], trees[i+1]))
		waiting := append(slices.Clone(paired), trees[i+2:]...)
		h.head.SetChildren(waiting)
		i += 2
	}
	if i < len(trees) {
		paired = append(paired, trees[i]) // an odd one out waits for the second pass
	}
	h.nodes.Drop("a")
	h.nodes.Drop("b")

	// Second pass, right to left: meld each tree into the one built from those after it.
	h.t.Note("Second pass: meld the " + strconv.Itoa(len(paired)) + " trees into one, from right to left")
	whole := paired[len(paired)-1]
	paired = paired[:len(paired)-1]
	for len(paired) > 0 {
		h.nodes.Pointer("a", paired[len(paired)-1])
		h.nodes.Pointer("b", whole)
		next := paired[len(paired)-1]
		paired = paired[:len(paired)-1]
		whole = h.meld(next, whole)
		waiting := append(slices.Clone(paired), whole)
		h.head.SetChildren(waiting)
	}
	h.nodes.Drop("a")
	h.nodes.Drop("b")
	h.setRoot(whole)
	return key, true
}

// meld makes two trees one: the root with the larger key becomes the first child of the other.
func (h *heap) meld(a, b *algoviz.Node) *algoviz.Node {
	aKey := a.Value()
	bKey := b.Value()
	if bKey < aKey {
		a, b = b, a
	}
	children := append([]*algoviz.Node{b}, a.Children()...)
	a.SetChildren(children)
	h.parent[b.ID()] = a
	return a
}

func (h *heap) setRoot(root *algoviz.Node) {
	h.root = root
	if root == nil {
		h.head.SetChildren(nil)
	} else {
		h.head.SetChildren([]*algoviz.Node{root})
	}
	h.nodes.Pointer("root", root)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	nodes := t.Nodes("heap", "tree")
	h := newHeap(t, nodes)
	for _, operation := range input.Get("operations").Items() {
		switch operation.At(0).Str() {
		case "insert":
			h.insert(operation.At(1).Int())
		case "extract_min":
			h.extractMin()
		case "decrease":
			h.decreaseKey(operation.At(1).Int(), operation.At(2).Int())
		}
	}
}
