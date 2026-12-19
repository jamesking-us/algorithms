// A binary min-heap: a complete binary tree in an array, with the smallest value at the root.
package binaryheap

import "algoviz"

// heap is a min-heap of integers with a fixed capacity. The children of items[i] are
// items[2i+1] and items[2i+2].
type heap struct {
	t        *algoviz.Tracer
	capacity int
	size     int
	items    *algoviz.Array
}

// newHeap starts with the given values, in any order, and arranges them as a heap.
func newHeap(t *algoviz.Tracer, capacity int, values []int) *heap {
	h := &heap{t: t, capacity: capacity, size: len(values), items: t.Array("items", padded(values, capacity), "heap")}
	h.items.Range("heap", 0, h.size-1)
	h.t.Set("size", h.size)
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
	h.size++
	h.items.Range("heap", 0, h.size-1)
	h.t.Set("size", h.size)
	h.siftUp(h.size - 1)
	return true
}

// peek returns the smallest value, which stays in the heap; false if the heap is empty.
func (h *heap) peek() (int, bool) {
	if h.size == 0 {
		h.t.Note("The heap is empty: nothing to peek at")
		return 0, false
	}
	return h.items.Get(0), true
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
		h.items.Swap(0, last) // the last leaf takes the root's place
	}
	h.size--
	h.items.Range("heap", 0, h.size-1)
	h.items.Set(last, 0)
	h.t.Set("size", h.size)
	h.siftDown(0)
	return smallest, true
}

// values returns the values in array order, untraced.
func (h *heap) values() []int {
	return h.items.Values()[:h.size]
}

// padded returns the values followed by zeros, one slot for each unit of capacity.
func padded(values []int, capacity int) []int {
	out := make([]int, capacity)
	copy(out, values)
	return out
}

// heapify is Floyd's construction: sift down every parent, from the last one back to the root.
func (h *heap) heapify() {
	h.t.Note("Heapify: sift down every parent, from the last one back to the root")
	for i := h.size/2 - 1; i >= 0; i-- {
		h.siftDown(i)
	}
}

// siftUp lets items[i] rise while it is smaller than its parent, items[(i-1)/2].
func (h *heap) siftUp(i int) {
	for i > 0 {
		parent := (i - 1) / 2
		if !h.items.Less(i, parent) {
			break
		}
		h.items.Swap(i, parent)
		i = parent
	}
}

// siftDown lets items[i] sink until neither child is smaller.
func (h *heap) siftDown(i int) {
	for 2*i+1 < h.size {
		child := 2*i + 1
		if child+1 < h.size && h.items.Less(child+1, child) {
			child++ // the smaller of the two children
		}
		if !h.items.Less(child, i) {
			break
		}
		h.items.Swap(i, child)
		i = child
	}
}

func apply(h *heap, operation algoviz.JSON) {
	switch operation.At(0).Str() {
	case "insert":
		h.insert(operation.At(1).Int())
	case "extract_min":
		h.extractMin()
	case "peek":
		h.peek()
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	h := newHeap(t, input.Get("capacity").Int(), input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		apply(h, operation)
	}
}
