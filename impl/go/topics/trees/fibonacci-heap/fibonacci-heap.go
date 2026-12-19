// A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out.
package fibonacciheap

import (
	"slices"
	"strconv"

	"algoviz"
)

// heap is a min-heap of distinct integers as a list of heap-ordered trees, the root list.
//
// Insert only adds a one-node tree to the root list. Extract-min does the postponed work: it
// consolidates the roots until no two have the same degree. Decrease-key cuts a node that has
// become smaller than its parent and makes it a root; a parent that loses a second child is cut as
// well, which keeps every tree bushy. A node that has lost one child is marked, and drawn black.
type heap struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	head   *algoviz.Node
	roots  []*algoviz.Node
	min    *algoviz.Node
	parent []*algoviz.Node // by node number
	marked []bool
	byKey  map[int]*algoviz.Node // to find the node an operation names
	size   int
}

func newHeap(t *algoviz.Tracer, nodes *algoviz.Nodes) *heap {
	return &heap{t: t, nodes: nodes, head: nodes.Create(0, "H"), byKey: map[int]*algoviz.Node{}}
}

// insert adds a one-node tree to the root list, and nothing more.
func (h *heap) insert(key int) {
	x := h.nodes.Create(key)
	for len(h.parent) < x.ID()+1 {
		h.parent = append(h.parent, nil)
		h.marked = append(h.marked, false)
	}
	h.byKey[key] = x
	h.roots = append(h.roots, x)
	h.head.SetChildren(h.roots)
	if h.min == nil {
		h.setMin(x)
	} else {
		xKey := x.Value()
		minKey := h.min.Value()
		if xKey < minKey {
			h.setMin(x)
		}
	}
	h.size++
	h.showSize()
}

// extractMin takes out the minimum root, makes its children roots, then consolidates.
func (h *heap) extractMin() {
	z := h.min
	if z == nil {
		h.t.Note("The heap is empty: nothing to extract")
		return
	}
	key := z.Peek()
	h.t.Set("extracted", key)
	delete(h.byKey, key)
	children := z.Children()
	z.SetChildren(nil)
	for _, child := range children {
		h.parent[child.ID()] = nil
		h.unmark(child)
	}
	at := slices.Index(h.roots, z)
	h.roots = slices.Insert(slices.Delete(h.roots, at, at+1), at, children...)
	h.head.SetChildren(h.roots)
	h.nodes.Free(z)
	h.size--
	if len(h.roots) > 0 {
		h.consolidate()
	} else {
		h.setMin(nil)
	}
	h.showSize()
}

// decreaseKey lowers a key. If it is now smaller than its parent's, it is cut off and made a root.
func (h *heap) decreaseKey(key, smaller int) {
	x := h.byKey[key]
	delete(h.byKey, key)
	h.byKey[smaller] = x
	x.SetValue(smaller)
	p := h.parent[x.ID()]
	if p != nil {
		parentKey := p.Value()
		if smaller < parentKey {
			h.t.Note(strconv.Itoa(smaller) + " is now smaller than its parent " + strconv.Itoa(parentKey) + ": cut it off")
			h.cut(x, p)
			h.cascadingCut(p)
		} else {
			h.t.Note(strconv.Itoa(smaller) + " is not smaller than its parent " + strconv.Itoa(parentKey) +
				": the order holds, nothing moves")
		}
	}
	minKey := h.min.Value()
	if smaller < minKey {
		h.setMin(x)
	}
	h.showSize()
}

func (h *heap) showSize() {
	h.t.Set("size", h.size)
	h.t.Set("roots", len(h.roots))
}

func (h *heap) setMin(x *algoviz.Node) {
	h.min = x
	h.nodes.Pointer("min", x)
}

// consolidate links roots of equal degree until every degree occurs once. A[d] is the root of
// degree d seen so far.
func (h *heap) consolidate() {
	h.t.Note("Consolidate: link roots of the same degree until no two are left")
	var table []*algoviz.Node
	snapshot := slices.Clone(h.roots)
	for _, w := range snapshot {
		h.nodes.Pointer("w", w)
		x := w
		d := x.ChildCount()
		for d < len(table) && table[d] != nil {
			y := table[d]
			xKey := x.Value()
			yKey := y.Value()
			if yKey < xKey {
				x, y = y, x
			}
			h.link(y, x)
			table[d] = nil
			h.nodes.Drop("A[" + strconv.Itoa(d) + "]")
			d++
		}
		for len(table) <= d {
			table = append(table, nil)
		}
		table[d] = x
		h.nodes.Pointer("A["+strconv.Itoa(d)+"]", x)
	}
	h.nodes.Drop("w")
	for d := range table {
		if table[d] != nil {
			h.nodes.Drop("A[" + strconv.Itoa(d) + "]")
		}
	}
	// The new minimum is one of the few roots left.
	best := h.roots[0]
	bestKey := best.Value()
	for k := 1; k < len(h.roots); k++ {
		key := h.roots[k].Value()
		if key < bestKey {
			best = h.roots[k]
			bestKey = key
		}
	}
	h.setMin(best)
}

// link makes root y, with the larger key, the last child of root x.
func (h *heap) link(y, x *algoviz.Node) {
	at := slices.Index(h.roots, y)
	h.roots = slices.Delete(h.roots, at, at+1)
	children := append(x.Children(), y)
	x.SetChildren(children)
	h.head.SetChildren(h.roots)
	h.parent[y.ID()] = x
	h.unmark(y)
}

// cut moves x, with its subtree, from under p to the root list.
func (h *heap) cut(x, p *algoviz.Node) {
	var rest []*algoviz.Node
	for _, child := range p.Children() {
		if child != x {
			rest = append(rest, child)
		}
	}
	p.SetChildren(rest)
	h.roots = append(h.roots, x)
	h.head.SetChildren(h.roots)
	h.parent[x.ID()] = nil
	h.unmark(x)
}

// cascadingCut: y has just lost a child. The first time, mark it; the second time, cut it too
// and go up.
func (h *heap) cascadingCut(y *algoviz.Node) {
	z := h.parent[y.ID()]
	if z == nil {
		return // a root may lose any number of children
	}
	if !h.marked[y.ID()] {
		h.marked[y.ID()] = true
		y.Colour("black")
		h.t.Note(strconv.Itoa(y.Peek()) + " has lost a child: mark it")
	} else {
		h.t.Note(strconv.Itoa(y.Peek()) + " was marked and has lost a second child: cut it too")
		h.cut(y, z)
		h.cascadingCut(z)
	}
}

func (h *heap) unmark(x *algoviz.Node) {
	if h.marked[x.ID()] {
		h.marked[x.ID()] = false
		x.Colour("")
	}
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
