// A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand.
package minmaxheap

import "algoviz"

// isMinLevel reports whether items[i] is on a min level: the root's level, then every second
// level below it.
func isMinLevel(i int) bool {
	level := 0
	for i > 0 {
		i = (i - 1) / 2
		level++
	}
	return level%2 == 0
}

// heap is a min-max heap of integers with a fixed capacity, stored as a binary heap is.
//
// Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value on
// a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is the
// root and the largest is one of the root's two children.
type heap struct {
	t        *algoviz.Tracer
	capacity int
	size     int
	items    *algoviz.Array
}

func newHeap(t *algoviz.Tracer, capacity int) *heap {
	h := &heap{t: t, capacity: capacity, items: t.Array("items", make([]int, capacity), "heap")}
	h.items.Range("heap", 0, -1)
	h.t.Set("size", 0)
	return h
}

// insert adds a value in the next free slot and lets it rise among the min or the max levels.
// Refused when full.
func (h *heap) insert(value int) bool {
	if h.size == h.capacity {
		h.t.Note("The heap is full: insert refused")
		return false
	}
	i := h.size
	h.items.Set(i, value)
	h.size++
	h.items.Range("heap", 0, h.size-1)
	h.t.Set("size", h.size)
	h.pushUp(i)
	return true
}

// deleteMin removes and returns the smallest value, the root; false if the heap is empty.
func (h *heap) deleteMin() (int, bool) {
	if h.size == 0 {
		h.t.Note("The heap is empty: delete_min refused")
		return 0, false
	}
	h.t.Note("The smallest value is the root")
	return h.removeAt(0, "min"), true
}

// deleteMax removes and returns the largest value, the larger child of the root; false if the
// heap is empty.
func (h *heap) deleteMax() (int, bool) {
	if h.size == 0 {
		h.t.Note("The heap is empty: delete_max refused")
		return 0, false
	}
	at := 0
	if h.size == 2 {
		at = 1
	} else if h.size > 2 {
		if h.items.Less(1, 2) {
			at = 2
		} else {
			at = 1
		}
	}
	if at > 0 {
		h.t.Note("The largest value is the larger child of the root")
	} else {
		h.t.Note("One value: it is the largest too")
	}
	return h.removeAt(at, "max"), true
}

// values returns the values in array order, untraced.
func (h *heap) values() []int {
	return h.items.Values()[:h.size]
}

// pushUp compares the new value with its parent once to learn which kind of level it belongs
// to, then climbs by grandparents.
func (h *heap) pushUp(i int) {
	if i == 0 {
		return
	}
	parent := (i - 1) / 2
	if isMinLevel(i) {
		if h.items.Less(parent, i) {
			h.t.Note("Larger than its parent, a max node: swap, then climb the max levels by grandparents")
			h.items.Swap(i, parent)
			h.pushUpMax(parent)
		} else {
			h.t.Note("Not larger than its parent, a max node: climb the min levels by grandparents")
			h.pushUpMin(i)
		}
	} else {
		if h.items.Less(i, parent) {
			h.t.Note("Smaller than its parent, a min node: swap, then climb the min levels by grandparents")
			h.items.Swap(i, parent)
			h.pushUpMin(parent)
		} else {
			h.t.Note("Not smaller than its parent, a min node: climb the max levels by grandparents")
			h.pushUpMax(i)
		}
	}
}

// pushUpMin rises two levels at a time while smaller than the grandparent.
func (h *heap) pushUpMin(i int) {
	for i > 2 {
		grandparent := ((i-1)/2 - 1) / 2
		if !h.items.Less(i, grandparent) {
			break
		}
		h.items.Swap(i, grandparent)
		i = grandparent
	}
}

// pushUpMax rises two levels at a time while larger than the grandparent.
func (h *heap) pushUpMax(i int) {
	for i > 2 {
		grandparent := ((i-1)/2 - 1) / 2
		if !h.items.Less(grandparent, i) {
			break
		}
		h.items.Swap(i, grandparent)
		i = grandparent
	}
}

// removeAt takes items[at] out: the last leaf takes its place and sinks.
func (h *heap) removeAt(at int, which string) int {
	h.items.Mark(at, "target")
	removed := h.items.Get(at)
	h.t.Set(which, removed)
	last := h.size - 1
	if at != last {
		h.items.Swap(at, last) // the last leaf takes the removed value's place
	}
	h.size--
	h.items.Range("heap", 0, h.size-1)
	h.items.Set(last, 0)
	h.items.Mark(at, "idle")
	h.t.Set("size", h.size)
	if at < h.size {
		h.pushDown(at)
	}
	return removed
}

func (h *heap) pushDown(i int) {
	if isMinLevel(i) {
		h.pushDownMin(i)
	} else {
		h.pushDownMax(i)
	}
}

// pushDownMin sinks on the min levels: swap with the smallest child or grandchild while it is smaller.
func (h *heap) pushDownMin(i int) {
	for 2*i+1 < h.size {
		m := h.extremeBelow(i, true)
		if m > 2*i+2 { // a grandchild
			if !h.items.Less(m, i) {
				break
			}
			h.items.Swap(m, i)
			parent := (m - 1) / 2
			if h.items.Less(parent, m) { // it may now be larger than the max level between them
				h.items.Swap(m, parent)
			}
			i = m
		} else { // a child, on a max level: the value has no grandchildren to pass
			if h.items.Less(m, i) {
				h.items.Swap(m, i)
			}
			break
		}
	}
}

// pushDownMax sinks on the max levels: swap with the largest child or grandchild while it is larger.
func (h *heap) pushDownMax(i int) {
	for 2*i+1 < h.size {
		m := h.extremeBelow(i, false)
		if m > 2*i+2 { // a grandchild
			if !h.items.Less(i, m) {
				break
			}
			h.items.Swap(m, i)
			parent := (m - 1) / 2
			if h.items.Less(m, parent) { // it may now be smaller than the min level between them
				h.items.Swap(m, parent)
			}
			i = m
		} else { // a child, on a min level
			if h.items.Less(i, m) {
				h.items.Swap(m, i)
			}
			break
		}
	}
}

// extremeBelow returns the index of the smallest (or largest) of the children and
// grandchildren of items[i].
func (h *heap) extremeBelow(i int, smallest bool) int {
	firstChild := 2*i + 1
	candidates := []int{firstChild + 1, 2*firstChild + 1, 2*firstChild + 2, 2*firstChild + 3, 2*firstChild + 4}
	best := firstChild
	for _, c := range candidates {
		if c >= h.size {
			break
		}
		var better bool
		if smallest {
			better = h.items.Less(c, best)
		} else {
			better = h.items.Less(best, c)
		}
		if better {
			best = c
		}
	}
	return best
}

func apply(h *heap, operation algoviz.JSON) {
	switch operation.At(0).Str() {
	case "insert":
		h.insert(operation.At(1).Int())
	case "delete_min":
		h.deleteMin()
	case "delete_max":
		h.deleteMax()
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	h := newHeap(t, input.Get("capacity").Int())
	for _, operation := range input.Get("operations").Items() {
		apply(h, operation)
	}
}
