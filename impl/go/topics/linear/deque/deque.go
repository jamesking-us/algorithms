// A deque (double-ended queue): values go in and out at both ends of a circular array.
package deque

import "algoviz"

type deque struct {
	t        *algoviz.Tracer
	capacity int
	items    *algoviz.Array
	front    int // index of the first value
	back     int // index of the slot just past the last value
	count    int
}

func newDeque(t *algoviz.Tracer, capacity int) *deque {
	d := &deque{t: t, capacity: capacity, items: t.Array("items", make([]int, capacity))}
	d.items.Pointer("front", d.front)
	d.items.Pointer("back", d.back)
	t.Set("count", d.count)
	return d
}

// pushBack adds a value at the back. Refused when every slot is in use.
func (d *deque) pushBack(value int) bool {
	if d.count == d.capacity {
		d.t.Note("The deque is full: push refused")
		return false
	}
	d.items.Set(d.back, value)
	d.items.Mark(d.back, "active")
	d.back = (d.back + 1) % d.capacity
	d.items.Pointer("back", d.back)
	d.count++
	d.t.Set("count", d.count)
	return true
}

// pushFront adds a value at the front. Refused when every slot is in use.
func (d *deque) pushFront(value int) bool {
	if d.count == d.capacity {
		d.t.Note("The deque is full: push refused")
		return false
	}
	d.front = (d.front - 1 + d.capacity) % d.capacity // before slot 0 comes the last slot
	d.items.Pointer("front", d.front)
	d.items.Set(d.front, value)
	d.items.Mark(d.front, "active")
	d.count++
	d.t.Set("count", d.count)
	return true
}

// popFront removes the first value and returns it, and false if the deque is empty.
func (d *deque) popFront() (int, bool) {
	if d.count == 0 {
		d.t.Note("The deque is empty: pop refused")
		return 0, false
	}
	value := d.items.Get(d.front)
	d.items.Mark(d.front, "idle")
	d.front = (d.front + 1) % d.capacity
	d.items.Pointer("front", d.front)
	d.count--
	d.t.Set("count", d.count)
	return value, true
}

// popBack removes the last value and returns it, and false if the deque is empty.
func (d *deque) popBack() (int, bool) {
	if d.count == 0 {
		d.t.Note("The deque is empty: pop refused")
		return 0, false
	}
	d.back = (d.back - 1 + d.capacity) % d.capacity
	d.items.Pointer("back", d.back)
	value := d.items.Get(d.back)
	d.items.Mark(d.back, "idle")
	d.count--
	d.t.Set("count", d.count)
	return value, true
}

func apply(d *deque, operation algoviz.JSON) {
	switch name := operation.At(0).Str(); name {
	case "push_front":
		d.pushFront(operation.At(1).Int())
	case "push_back":
		d.pushBack(operation.At(1).Int())
	case "pop_front":
		d.popFront()
	case "pop_back":
		d.popBack()
	default:
		panic("unknown operation: " + name)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	d := newDeque(t, input.Get("capacity").Int())
	for _, operation := range input.Get("operations").Items() {
		apply(d, operation)
	}
}
