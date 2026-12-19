// A circular buffer: a queue in a fixed array whose two ends wrap around to the start.
package circularbuffer

import "algoviz"

type circularBuffer struct {
	t        *algoviz.Tracer
	capacity int
	items    *algoviz.Array
	head     int // index of the oldest value: the next to leave
	tail     int // index of the slot the next value goes into
	count    int
}

func newCircularBuffer(t *algoviz.Tracer, capacity int) *circularBuffer {
	b := &circularBuffer{t: t, capacity: capacity, items: t.Array("items", make([]int, capacity))}
	b.items.Pointer("head", b.head)
	b.items.Pointer("tail", b.tail)
	t.Set("count", b.count)
	return b
}

// enqueue stores a value at the tail. Refused when every slot is in use.
func (b *circularBuffer) enqueue(value int) bool {
	if b.count == b.capacity {
		b.t.Note("The buffer is full: enqueue refused")
		return false
	}
	b.items.Set(b.tail, value)
	b.items.Mark(b.tail, "active")
	b.tail = (b.tail + 1) % b.capacity // past the last slot comes slot 0
	b.items.Pointer("tail", b.tail)
	b.count++
	b.t.Set("count", b.count)
	return true
}

// dequeue takes the oldest value from the head and returns it, and false if the buffer is empty.
func (b *circularBuffer) dequeue() (int, bool) {
	if b.count == 0 {
		b.t.Note("The buffer is empty: dequeue refused")
		return 0, false
	}
	value := b.items.Get(b.head)
	b.items.Mark(b.head, "idle")
	b.head = (b.head + 1) % b.capacity
	b.items.Pointer("head", b.head)
	b.count--
	b.t.Set("count", b.count)
	return value, true
}

func apply(buffer *circularBuffer, operation algoviz.JSON) {
	switch name := operation.At(0).Str(); name {
	case "enqueue":
		buffer.enqueue(operation.At(1).Int())
	case "dequeue":
		buffer.dequeue()
	default:
		panic("unknown operation: " + name)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	buffer := newCircularBuffer(t, input.Get("capacity").Int())
	for _, operation := range input.Get("operations").Items() {
		apply(buffer, operation)
	}
}
