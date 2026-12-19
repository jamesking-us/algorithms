// A queue: first in, first out. Built on singly linked nodes, it never fills up.
package queue

import "algoviz"

type queue struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	front *algoviz.Node // the oldest value: the next to leave
	back  *algoviz.Node // the newest value
}

func newQueue(t *algoviz.Tracer) *queue {
	return &queue{t: t, nodes: t.Nodes("list", "list")}
}

// enqueue adds a value at the back. Constant time.
func (q *queue) enqueue(value int) {
	node := q.nodes.Create(value)
	if q.back == nil {
		q.front = node
		q.nodes.Pointer("front", q.front)
	} else {
		q.back.SetNext(node)
	}
	q.back = node
	q.nodes.Pointer("back", q.back)
}

// dequeue removes the value at the front and returns it, and false if the queue is empty.
func (q *queue) dequeue() (int, bool) {
	node := q.front
	if node == nil {
		q.t.Note("The queue is empty: dequeue refused")
		return 0, false
	}
	value := node.Value()
	q.front = node.Next()
	q.nodes.Pointer("front", q.front)
	if q.front == nil {
		q.back = nil
		q.nodes.Pointer("back", q.back)
	}
	q.nodes.Free(node)
	return value, true
}

// peek returns the value at the front without removing it, and false if the queue is empty.
func (q *queue) peek() (int, bool) {
	if q.front == nil {
		q.t.Note("The queue is empty: nothing to peek at")
		return 0, false
	}
	return q.front.Value(), true
}

func apply(q *queue, operation algoviz.JSON) {
	switch name := operation.At(0).Str(); name {
	case "enqueue":
		q.enqueue(operation.At(1).Int())
	case "dequeue":
		q.dequeue()
	case "peek":
		q.peek()
	default:
		panic("unknown operation: " + name)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	q := newQueue(t)
	for _, operation := range input.Get("operations").Items() {
		apply(q, operation)
	}
}
