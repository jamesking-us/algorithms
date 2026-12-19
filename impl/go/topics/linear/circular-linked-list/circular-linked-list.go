// A circular linked list: the last node links back to the first, so the list has no end.
package circularlinkedlist

import "algoviz"

// ring is a ring of nodes known by its tail. The head is the node after the tail, one step away.
type ring struct {
	nodes *algoviz.Nodes
	tail  *algoviz.Node
	size  int
}

func newRing(t *algoviz.Tracer) *ring {
	return &ring{nodes: t.Nodes("ring", "list")}
}

// pushFront adds a value before the head: the new node goes in after the tail.
func (r *ring) pushFront(value int) {
	node := r.nodes.Create(value)
	if r.tail == nil {
		node.SetNext(node) // one node alone links to itself
		r.tail = node
		r.nodes.Pointer("tail", r.tail)
	} else {
		node.SetNext(r.tail.Next())
		r.tail.SetNext(node)
	}
	r.size++
}

// pushBack adds a value after the tail: the same two links as pushFront, and then the tail
// moves on to it.
func (r *ring) pushBack(value int) {
	r.pushFront(value)
	r.tail = r.tail.Next()
	r.nodes.Pointer("tail", r.tail)
}

// rotate makes the head the tail. Nothing is relinked: only the tail moves one step.
func (r *ring) rotate() {
	if r.tail != nil {
		r.tail = r.tail.Next()
		r.nodes.Pointer("tail", r.tail)
	}
}

// removeAfter unlinks the node after prev and returns its value.
func (r *ring) removeAfter(prev *algoviz.Node) int {
	target := prev.Next()
	value := target.Value()
	if target == prev {
		r.tail = nil
		r.nodes.Pointer("tail", nil)
	} else {
		prev.SetNext(target.Next())
		if target == r.tail {
			r.tail = prev
			r.nodes.Pointer("tail", r.tail)
		}
	}
	r.nodes.Free(target)
	r.size--
	return value
}

// popFront removes and returns the head's value, and false if the ring is empty.
func (r *ring) popFront() (int, bool) {
	if r.tail == nil {
		return 0, false
	}
	return r.removeAfter(r.tail), true
}

// josephus counts round the ring and removes every step-th node until one is left. It returns
// the survivor's value, and false if the ring is empty.
func josephus(r *ring, step int, out *algoviz.List[int]) (int, bool) {
	if r.tail == nil {
		return 0, false
	}
	prev := r.tail
	for r.size > 1 {
		for count := 0; count < step-1; count++ {
			prev = prev.Next()
			r.nodes.Pointer("prev", prev)
		}
		out.Append(r.removeAfter(prev))
	}
	r.nodes.Drop("prev")
	return r.tail.Value(), true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	r := newRing(t)
	for _, value := range input.Get("values").Items() {
		r.pushBack(value.Int())
	}
	var out *algoviz.List[int]
	for _, operation := range input.Get("operations").Items() {
		switch name := operation.At(0).Str(); name {
		case "push_front":
			r.pushFront(operation.At(1).Int())
		case "push_back":
			r.pushBack(operation.At(1).Int())
		case "rotate":
			r.rotate()
		case "pop_front":
			r.popFront()
		case "josephus":
			if out == nil {
				out = t.List("removed")
			}
			if survivor, ok := josephus(r, operation.At(1).Int(), out); ok {
				t.Set("survivor", survivor)
			}
		default:
			panic("unknown operation: " + name)
		}
	}
}
