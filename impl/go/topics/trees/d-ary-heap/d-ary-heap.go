// A d-ary min-heap: a complete tree in an array in which every node has up to d children.
package daryheap

import (
	"strconv"

	"algoviz"
)

// heap is a min-heap of integers with a fixed capacity. The children of items[i] are
// items[d*i+1] to items[d*i+d].
//
// The array is the heap. The tree below it draws the same values in the same places, so that
// the shape is visible: node i of the tree always shows items[i].
type heap struct {
	t        *algoviz.Tracer
	d        int
	capacity int
	size     int
	items    *algoviz.Array
	tree     *algoviz.Nodes
	shown    []*algoviz.Node
}

// newHeap starts with the given values, in any order, and arranges them as a heap.
func newHeap(t *algoviz.Tracer, d, capacity int, values []int) *heap {
	h := &heap{t: t, d: d, capacity: capacity, size: len(values)}
	h.items = t.Array("items", padded(values, capacity))
	h.tree = t.Nodes("tree", "tree")
	h.items.Extent(h.size, h.capacity)
	h.items.Range("heap", 0, h.size-1)
	for i := 0; i < h.size; i++ {
		h.grow(i)
	}
	h.showSize()
	if h.size > 1 {
		h.heapify()
	}
	return h
}

// insert adds a value in the next free slot and lets it rise. Refused when the heap is full.
func (h *heap) insert(value int) bool {
	if h.size == h.capacity {
		h.t.Note("The heap is full: insert refused")
		return false
	}
	h.items.Set(h.size, value)
	h.grow(h.size)
	h.size++
	h.items.Range("heap", 0, h.size-1)
	h.showSize()
	h.siftUp(h.size - 1)
	return true
}

// extractMin removes and returns the smallest value; false if the heap is empty.
func (h *heap) extractMin() (int, bool) {
	if h.size == 0 {
		h.t.Note("The heap is empty: extract_min refused")
		return 0, false
	}
	smallest := h.items.Get(0)
	h.t.Set("extracted", smallest)
	last := h.size - 1
	if last > 0 {
		h.exchange(0, last) // the last leaf takes the root's place
	}
	h.size--
	h.items.Extent(h.size, h.capacity)
	h.items.Range("heap", 0, h.size-1)
	h.shrink(last)
	h.showSize()
	h.siftDown(0)
	return smallest, true
}

// padded returns the values followed by zeros, one slot for each unit of capacity.
func padded(values []int, capacity int) []int {
	out := make([]int, capacity)
	copy(out, values)
	return out
}

func (h *heap) parent(i int) int     { return (i - 1) / h.d }
func (h *heap) firstChild(i int) int { return h.d*i + 1 }

// heapify is Floyd's construction: sift down every parent, from the last one back to the root.
func (h *heap) heapify() {
	h.t.Note("Heapify: sift down every parent, from the last one back to the root")
	for i := h.parent(h.size - 1); i >= 0; i-- {
		h.siftDown(i)
	}
}

// siftUp lets items[i] rise while it is smaller than its parent.
func (h *heap) siftUp(i int) {
	for i > 0 {
		above := h.parent(i)
		if !h.items.Less(i, above) {
			break
		}
		h.exchange(i, above)
		i = above
	}
}

// siftDown lets items[i] sink until none of its children is smaller. Finding the smallest
// child takes d - 1 comparisons.
func (h *heap) siftDown(i int) {
	for h.firstChild(i) < h.size {
		first := h.firstChild(i)
		last := min(first+h.d, h.size) - 1
		h.items.Range("children", first, last)
		best := first
		for child := first + 1; child <= last; child++ {
			if h.items.Less(child, best) {
				best = child
			}
		}
		if !h.items.Less(best, i) {
			break
		}
		h.exchange(i, best)
		i = best
	}
	h.items.Range("children", 1, 0)
}

// exchange swaps two slots of the array, and the two values the tree shows for them.
func (h *heap) exchange(i, j int) {
	h.items.Swap(i, j)
	h.shown[i].SetValue(h.items.Peek(i))
	h.shown[j].SetValue(h.items.Peek(j))
}

// grow draws slot i in the tree, as the last child of its parent.
func (h *heap) grow(i int) {
	node := h.tree.Create(h.items.Peek(i))
	node.Note("[" + strconv.Itoa(i) + "]")
	h.shown = append(h.shown, node)
	if i > 0 {
		above := h.shown[h.parent(i)]
		children := append(above.Children(), node)
		above.SetChildren(children)
	}
}

// shrink takes slot i, the last one, out of the tree.
func (h *heap) shrink(i int) {
	node := h.shown[len(h.shown)-1]
	h.shown = h.shown[:len(h.shown)-1]
	if i > 0 {
		above := h.shown[h.parent(i)]
		children := above.Children()
		children = children[:len(children)-1]
		above.SetChildren(children)
	}
	h.tree.Free(node)
}

// showSize shows the size, and the number of levels the tree needs for it.
func (h *heap) showSize() {
	h.t.Set("size", h.size)
	levels := 0
	full := 0 // how many slots the first levels levels hold
	width := 1
	for full < h.size {
		full += width
		width *= h.d
		levels++
	}
	h.t.Set("levels", levels)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	d := input.Get("d").Int()
	t.Set("d", d)
	h := newHeap(t, d, input.Get("capacity").Int(), input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		switch operation.At(0).Str() {
		case "insert":
			h.insert(operation.At(1).Int())
		case "extract_min":
			h.extractMin()
		}
	}
}
