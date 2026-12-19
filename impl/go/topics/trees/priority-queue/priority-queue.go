// A priority queue: items wait with a priority, and the one whose priority comes first is the next out.
package priorityqueue

import (
	"strconv"

	"algoviz"
)

// entry is an item and the priority it waits with.
type entry struct {
	item     int
	priority int
}

// queue holds items, numbered from 0, each waiting with a priority, on a binary heap of fixed
// capacity.
//
// Slot i of the heap holds priority[i] and, beside it, the item it belongs to, itemAt[i].
// position[item] is the slot an item is in, or -1: it is what lets changePriority find an item.
type queue struct {
	t            *algoviz.Tracer
	capacity     int
	highestFirst bool
	size         int
	priority     *algoviz.Array
	itemAt       []int
	position     *algoviz.Array
}

// newQueue makes an empty queue for items 0..itemLimit-1. The highest priority is served
// first, or the lowest.
func newQueue(t *algoviz.Tracer, capacity int, highestFirst bool, itemLimit int) *queue {
	q := &queue{t: t, capacity: capacity, highestFirst: highestFirst}
	q.priority = t.Array("priority", make([]int, capacity), "heap")
	q.itemAt = make([]int, capacity)
	positions := make([]int, itemLimit)
	for i := range positions {
		positions[i] = -1
	}
	q.position = t.Array("position", positions)
	q.priority.Range("heap", 0, -1)
	q.t.Set("size", q.size)
	return q
}

// push adds an item that is not in the queue. Refused when the queue is full.
func (q *queue) push(item, priority int) bool {
	if q.size == q.capacity {
		q.t.Note("The queue is full: push refused")
		return false
	}
	slot := q.size
	q.priority.Set(slot, priority)
	q.itemAt[slot] = item
	q.position.Set(item, slot)
	q.size++
	q.priority.Range("heap", 0, q.size-1)
	q.t.Set("size", q.size)
	q.siftUp(slot)
	return true
}

// peek returns the item that would be served next and its priority; false if the queue is empty.
func (q *queue) peek() (entry, bool) {
	if q.size == 0 {
		q.t.Note("The queue is empty: nothing to peek at")
		return entry{}, false
	}
	first := entry{q.itemAt[0], q.priority.Get(0)}
	q.t.Set("first", describe(first))
	return first, true
}

// pop removes and returns the item that is served next and its priority; false if the queue
// is empty.
func (q *queue) pop() (entry, bool) {
	if q.size == 0 {
		q.t.Note("The queue is empty: pop refused")
		return entry{}, false
	}
	first := entry{q.itemAt[0], q.priority.Get(0)}
	q.t.Set("popped", describe(first))
	last := q.size - 1
	if last > 0 {
		q.swap(0, last) // the last leaf takes the root's place
	}
	q.size--
	q.priority.Range("heap", 0, q.size-1)
	q.priority.Set(last, 0)
	q.position.Set(first.item, -1)
	q.t.Set("size", q.size)
	q.siftDown(0)
	return first, true
}

// changePriority gives a waiting item a new priority and moves it to where it now belongs.
func (q *queue) changePriority(item, priority int) bool {
	slot := -1
	if 0 <= item && item < q.position.Len() {
		slot = q.position.Get(item)
	}
	if slot == -1 {
		q.t.Note("Item " + strconv.Itoa(item) + " is not in the queue: nothing changes")
		return false
	}
	old := q.priority.Get(slot)
	q.priority.Set(slot, priority)
	if (priority > old) == q.highestFirst {
		q.siftUp(slot) // it is now served sooner than before
	} else {
		q.siftDown(slot)
	}
	return true
}

// entries returns the waiting entries in heap order, untraced.
func (q *queue) entries() []entry {
	var out []entry
	for i := 0; i < q.size; i++ {
		out = append(out, entry{q.itemAt[i], q.priority.Peek(i)})
	}
	return out
}

func describe(e entry) string {
	return "item " + strconv.Itoa(e.item) + ", priority " + strconv.Itoa(e.priority)
}

// before reports whether the priority in slot i is served before the one in slot j.
func (q *queue) before(i, j int) bool {
	if q.highestFirst {
		return q.priority.Less(j, i)
	}
	return q.priority.Less(i, j)
}

// swap exchanges two slots: the priorities, the items beside them, and the items' recorded positions.
func (q *queue) swap(i, j int) {
	q.priority.Swap(i, j)
	q.itemAt[i], q.itemAt[j] = q.itemAt[j], q.itemAt[i]
	q.position.Set(q.itemAt[i], i)
	q.position.Set(q.itemAt[j], j)
}

// siftUp lets slot i rise while it is served before its parent.
func (q *queue) siftUp(i int) {
	for i > 0 {
		parent := (i - 1) / 2
		if !q.before(i, parent) {
			break
		}
		q.swap(i, parent)
		i = parent
	}
}

// siftDown lets slot i sink until neither child is served before it.
func (q *queue) siftDown(i int) {
	for 2*i+1 < q.size {
		child := 2*i + 1
		if child+1 < q.size && q.before(child+1, child) {
			child++ // the child that is served first
		}
		if !q.before(child, i) {
			break
		}
		q.swap(i, child)
		i = child
	}
}

// mergeSorted merges sorted lists into one: keep the head of every list in a queue and always
// take the smallest.
func mergeSorted(lists [][]int, t *algoviz.Tracer) []int {
	count := len(lists)
	var starts []int // where each list begins in the row that shows them end to end
	var row []int
	for _, values := range lists {
		starts = append(starts, len(row))
		row = append(row, values...)
	}
	source := t.Array("lists", row)
	for k := 0; k < count; k++ {
		if len(lists[k]) > 0 {
			source.Range("list "+strconv.Itoa(k), starts[k], starts[k]+len(lists[k])-1)
		}
	}
	q := newQueue(t, count, false, count)
	merged := t.List("merged")
	taken := make([]int, count) // how many values have been taken from each list
	for k := 0; k < count; k++ {
		if len(lists[k]) > 0 {
			head := source.Get(starts[k])
			source.Mark(starts[k], "active")
			q.push(k, head)
		}
	}
	for q.size > 0 {
		smallest, _ := q.pop()
		k := smallest.item
		at := starts[k] + taken[k] // where the value just taken sits in the row
		source.Mark(at, "path")
		merged.Append(smallest.priority)
		taken[k]++
		if taken[k] < len(lists[k]) {
			head := source.Get(at + 1) // the next head of the same list
			source.Mark(at+1, "active")
			q.push(k, head)
		}
	}
	return merged.Values()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Has("lists") {
		var lists [][]int
		for _, values := range input.Get("lists").Items() {
			lists = append(lists, values.Ints())
		}
		mergeSorted(lists, t)
		return
	}
	operations := input.Get("operations").Items()
	pushes := 0
	for _, operation := range operations {
		if operation.At(0).Str() == "push" {
			pushes++
		}
	}
	q := newQueue(t, input.Get("capacity").Int(), input.Get("first").Str() == "highest", pushes)
	nextItem := 0 // each push gets the next item number, like a ticket
	for _, operation := range operations {
		switch operation.At(0).Str() {
		case "push":
			q.push(nextItem, operation.At(1).Int())
			nextItem++
		case "pop":
			q.pop()
		case "peek":
			q.peek()
		case "change_priority":
			q.changePriority(operation.At(1).Int(), operation.At(2).Int())
		}
	}
}
