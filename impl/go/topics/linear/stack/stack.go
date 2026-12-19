// A stack: last in, first out. Built on an array of fixed capacity.
package stack

import "algoviz"

type stack struct {
	t     *algoviz.Tracer
	items *algoviz.Array
	top   int // index of the newest value; -1 when the stack is empty
}

func newStack(t *algoviz.Tracer, capacity int) *stack {
	return &stack{t: t, items: t.Array("items", make([]int, capacity)), top: -1}
}

// push puts a value on top. Refused when every slot is in use.
func (s *stack) push(value int) bool {
	if s.top == s.items.Len()-1 {
		s.t.Note("The stack is full: push refused")
		return false
	}
	s.top++
	s.items.Pointer("top", s.top)
	s.items.Set(s.top, value)
	s.items.Range("in use", 0, s.top)
	return true
}

// pop takes the top value off and returns it, and false if the stack is empty.
func (s *stack) pop() (int, bool) {
	if s.top == -1 {
		s.t.Note("The stack is empty: pop refused")
		return 0, false
	}
	value := s.items.Get(s.top)
	s.top-- // the value stays in its slot, but the slot is no longer in use
	s.items.Pointer("top", s.top)
	s.items.Range("in use", 0, s.top)
	return value, true
}

// peek returns the top value without removing it, and false if the stack is empty.
func (s *stack) peek() (int, bool) {
	if s.top == -1 {
		s.t.Note("The stack is empty: nothing to peek at")
		return 0, false
	}
	return s.items.Get(s.top), true
}

func apply(s *stack, operation algoviz.JSON) {
	switch name := operation.At(0).Str(); name {
	case "push":
		s.push(operation.At(1).Int())
	case "pop":
		s.pop()
	case "peek":
		s.peek()
	default:
		panic("unknown operation: " + name)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	s := newStack(t, input.Get("capacity").Int())
	for _, operation := range input.Get("operations").Items() {
		apply(s, operation)
	}
}
