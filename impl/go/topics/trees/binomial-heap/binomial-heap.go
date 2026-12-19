// A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added.
package binomialheap

import (
	"slices"
	"strconv"

	"algoviz"
)

// binary writes the number in base 2.
func binary(n int) string {
	digits := ""
	for n > 0 {
		digits = strconv.Itoa(n%2) + digits
		n /= 2
	}
	if digits == "" {
		return "0"
	}
	return digits
}

// heap is a min-heap of integers as a forest of binomial trees, at most one of each degree.
//
// The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the first
// child of the root of the other. So Bk has 2^k nodes and its root has k children. A heap of n
// values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered: a parent is
// never larger than its children. The roots hang under the heap's head, in increasing degree,
// and each is labelled with its tree's name.
type heap struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	label string
	head  *algoviz.Node
	roots []*algoviz.Node
	size  int
}

func newHeap(t *algoviz.Tracer, nodes *algoviz.Nodes, label string) *heap {
	return &heap{t: t, nodes: nodes, label: label, head: nodes.Create(0, label)}
}

func (h *heap) showSize() {
	h.t.Set("size of "+h.label, h.size)
	h.t.Set("in binary", binary(h.size))
}

// insert: a new value is a heap of one node, B0: add it as binary numbers are added, carrying.
func (h *heap) insert(key int) {
	node := h.nodes.Create(key)
	node.Note("B0")
	h.unite([]*algoviz.Node{node}, nil)
	h.size++
	h.showSize()
}

// minimum returns the root with the smallest key: the minimum is always a root.
func (h *heap) minimum() *algoviz.Node {
	var best *algoviz.Node
	bestKey := 0
	for _, root := range h.roots {
		key := root.Value()
		if best == nil || key < bestKey {
			best = root
			bestKey = key
			h.nodes.Pointer("min", best)
		}
	}
	return best
}

// extractMin removes the smallest root. Its children, youngest first, form a heap of their
// own: add it back.
func (h *heap) extractMin() bool {
	if len(h.roots) == 0 {
		h.t.Note("The heap is empty: nothing to extract")
		return false
	}
	best := h.minimum()
	key := best.Peek()
	h.t.Set("extracted", key)
	at := slices.Index(h.roots, best)
	h.roots = slices.Delete(h.roots, at, at+1)
	h.head.SetChildren(h.roots)
	// The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
	children := best.Children()
	slices.Reverse(children)
	rest := h.nodes.Create(0, "H'")
	best.SetChildren(nil)
	rest.SetChildren(children)
	for k, child := range children {
		child.Note("B" + strconv.Itoa(k))
	}
	h.nodes.Free(best)
	h.size--
	h.unite(children, rest)
	h.showSize()
	return true
}

// unite takes in the trees of another heap: merge the two root lists by degree, then link
// equal pairs.
func (h *heap) unite(others []*algoviz.Node, otherHead *algoviz.Node) {
	var merged []*algoviz.Node
	i := 0
	j := 0
	for i < len(h.roots) || j < len(others) {
		if j == len(others) || (i < len(h.roots) && h.roots[i].ChildCount() <= others[j].ChildCount()) {
			merged = append(merged, h.roots[i])
			i++
		} else {
			merged = append(merged, others[j])
			j++
		}
	}
	h.roots = merged
	h.head.SetChildren(h.roots)
	if otherHead != nil {
		h.nodes.Free(otherHead)
	}

	// Now each degree occurs at most twice, or three times when a carry arrives. Walk the list,
	// and wherever two neighbours have the same degree, link them into one tree of the next
	// degree: that tree is the carry.
	i = 0
	for i+1 < len(h.roots) {
		x := h.roots[i]
		after := h.roots[i+1]
		h.nodes.Pointer("x", x)
		degree := x.ChildCount()
		if degree != after.ChildCount() {
			i++ // a single tree of this degree: the bit is 1, no carry
		} else if i+2 < len(h.roots) && h.roots[i+2].ChildCount() == degree {
			i++ // three of this degree: keep the first, link the other two
		} else {
			xKey := x.Value()
			afterKey := after.Value()
			if xKey <= afterKey {
				h.link(after, x)
				h.roots = slices.Delete(h.roots, i+1, i+2)
			} else {
				h.link(x, after)
				h.roots = slices.Delete(h.roots, i, i+1)
			}
			h.head.SetChildren(h.roots)
		}
	}
	h.nodes.Drop("x")
}

// link makes two trees Bk one B(k+1): the root with the larger key becomes the first child of
// the other.
func (h *heap) link(child, root *algoviz.Node) {
	degree := root.ChildCount()
	h.t.Note("Two B" + strconv.Itoa(degree) + " trees: link them into one B" + strconv.Itoa(degree+1) +
		", with the smaller key on top")
	children := append([]*algoviz.Node{child}, root.Children()...)
	root.SetChildren(children)
	child.Note("")
	root.Note("B" + strconv.Itoa(root.ChildCount()))
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	nodes := t.Nodes("heap", "tree")
	two := input.Has("second")
	label := "H"
	if two {
		label = "H1"
	}
	h := newHeap(t, nodes, label)
	for _, key := range input.Get("first").Ints() {
		h.insert(key)
	}
	var other *heap
	if two {
		other = newHeap(t, nodes, "H2")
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
			if other != nil {
				t.Note("Union: " + strconv.Itoa(other.size) + " values join " + strconv.Itoa(h.size) + ", as " +
					binary(other.size) + " + " + binary(h.size) + " in binary")
				h.unite(other.roots, other.head)
				h.size += other.size
				h.showSize()
			}
		}
	}
}
