// A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children.
package skewheap

import (
	"strconv"

	"algoviz"
)

// heap is a min-heap of integers as a heap-ordered binary tree, with no balance information at all.
//
// Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
// checking which side is shorter it swaps the children of every node on the way. A long right
// spine can appear, but merging along it swaps it over to the left, so a run of operations
// costs O(log n) each on average. On screen, each right subtree is cut off while it is merged,
// so the heaps waiting to be merged stand apart.
type heap struct {
	t       *algoviz.Tracer
	nodes   *algoviz.Nodes
	name    string
	pointer string
	root    *algoviz.Node
	size    int
}

// newHeap: name labels the numbers shown, and pointer the tag on the root.
func newHeap(t *algoviz.Tracer, nodes *algoviz.Nodes, name, pointer string) *heap {
	return &heap{t: t, nodes: nodes, name: name, pointer: pointer}
}

// insert: a new key is a heap of one node: merge it in.
func (h *heap) insert(key int) {
	node := h.nodes.Create(key)
	h.root = h.merge(h.root, node)
	h.size++
	h.show()
}

// extractMin removes the root, the smallest key, and merges its two subtrees.
func (h *heap) extractMin() (int, bool) {
	if h.root == nil {
		h.t.Note("The heap is empty: nothing to extract")
		return 0, false
	}
	top := h.root
	key := top.Peek()
	h.t.Set("extracted", key)
	left := top.Left()
	right := top.Right()
	h.nodes.Free(top)
	h.root = h.merge(left, right)
	h.size--
	h.show()
	return key, true
}

// unite takes in every key of another heap, with one merge.
func (h *heap) unite(other *heap) {
	h.t.Note("Merge the two heaps, " + strconv.Itoa(h.size) + " and " + strconv.Itoa(other.size) +
		" keys, along their right spines")
	h.nodes.Drop(other.pointer)
	h.root = h.merge(h.root, other.root)
	h.size += other.size
	other.root = nil
	other.size = 0
	h.t.Set("size of "+other.name, nil)
	h.t.Set("right spine of "+other.name, nil)
	h.show()
}

// merge merges two heaps: the smaller root stays on top, its right subtree merges with the
// other heap, and the children swap.
func (h *heap) merge(a, b *algoviz.Node) *algoviz.Node {
	if a == nil {
		return b
	}
	if b == nil {
		return a
	}
	h.t.Enter("merge", "a", a.Peek(), "b", b.Peek())
	aKey := a.Value()
	bKey := b.Value()
	if bKey < aKey {
		a, b = b, a // a is the root with the smaller key
	}
	rest := a.Right()
	if rest != nil {
		a.SetRight(nil) // cut the right subtree off: it merges with b
	}
	merged := h.merge(rest, b)
	left := a.Left()
	a.SetLeft(merged) // swap the children: the merged heap goes on the left,
	if left != nil {
		a.SetRight(left) // and the old left subtree moves right
	}
	h.t.Exit()
	return a
}

// show points at the root, and shows the size and the length of the right spine.
func (h *heap) show() {
	h.nodes.Pointer(h.pointer, h.root)
	spine := 0
	for node := h.root; node != nil; node = node.Right() {
		spine++
	}
	h.t.Set("size of "+h.name, h.size)
	h.t.Set("right spine of "+h.name, spine)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	nodes := t.Nodes("heap", "tree")
	two := input.Has("second")
	name := "H"
	if two {
		name = "H1"
	}
	h := newHeap(t, nodes, name, "root")
	for _, key := range input.Get("first").Ints() {
		h.insert(key)
	}
	other := newHeap(t, nodes, "H2", "H2")
	if two {
		for _, key := range input.Get("second").Ints() {
			other.insert(key)
		}
	}
	for _, operation := range input.Get("operations").Items() {
		switch operation.At(0).Str() {
		case "insert":
			h.insert(operation.At(1).Int())
		case "extract_min":
			h.extractMin()
		case "union":
			if two {
				h.unite(other)
			}
		}
	}
}
