// A leftist heap: a min-heap as a binary tree whose right spine is kept short, so that two heaps merge quickly.
package leftistheap

import (
	"strconv"

	"algoviz"
)

// heap is a min-heap of integers as a heap-ordered binary tree that leans to the left.
//
// The null path length of a node, npl, is the number of links on the shortest path from it
// down to an empty place: 0 for a node with an empty side, and -1 for the empty tree itself.
// In a leftist heap no node's left child has a smaller npl than its right child. So the right
// spine is a shortest way down, and it has at most log2(n + 1) nodes. Every operation is a
// merge, and a merge walks down the two right spines only. On screen, each right subtree is
// cut off while it is merged, so the heaps waiting to be merged stand apart.
type heap struct {
	t       *algoviz.Tracer
	nodes   *algoviz.Nodes
	npl     *[]int
	name    string
	pointer string
	root    *algoviz.Node
	size    int
}

// newHeap: npl holds the null path length of each node, by node number, shared by heaps that
// may merge. name labels the numbers shown, and pointer the tag on the root.
func newHeap(t *algoviz.Tracer, nodes *algoviz.Nodes, npl *[]int, name, pointer string) *heap {
	return &heap{t: t, nodes: nodes, npl: npl, name: name, pointer: pointer}
}

// insert: a new key is a heap of one node: merge it in.
func (h *heap) insert(key int) {
	node := h.nodes.Create(key)
	*h.npl = append(*h.npl, 0)
	node.Note("npl=0")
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

func (h *heap) nullPathLength(node *algoviz.Node) int {
	if node == nil {
		return -1
	}
	return (*h.npl)[node.ID()]
}

// merge merges two heaps: the smaller root stays on top and its right subtree merges with the
// other heap.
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
		a.SetRight(nil) // cut the right subtree off: it merges with b, and the result hangs here
	}
	merged := h.merge(rest, b)
	if h.nullPathLength(a.Left()) < h.nullPathLength(merged) {
		h.t.Note("Under " + strconv.Itoa(a.Peek()) +
			" the merged heap has the larger npl: it goes on the left, and the left child moves right")
		left := a.Left()
		a.SetLeft(merged)
		if left != nil {
			a.SetRight(left)
		}
	} else {
		a.SetRight(merged)
	}
	npl := h.nullPathLength(a.Right()) + 1
	if npl != (*h.npl)[a.ID()] {
		(*h.npl)[a.ID()] = npl
		a.Note("npl=" + strconv.Itoa(npl))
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
	var npl []int
	name := "H"
	if two {
		name = "H1"
	}
	h := newHeap(t, nodes, &npl, name, "root")
	for _, key := range input.Get("first").Ints() {
		h.insert(key)
	}
	other := newHeap(t, nodes, &npl, "H2", "H2")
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
