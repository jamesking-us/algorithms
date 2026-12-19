package algoviz

import (
	"cmp"
	"slices"
)

// Item is what a sequence holds: integers (node numbers, cell numbers, values) or short
// strings (operators, process names, words), never both in one sequence.
type Item interface{ int | string }

type seq[T Item] struct {
	t     *Tracer
	id    string
	items []T
}

func newSeq[T Item](t *Tracer, id, kind string, of any) seq[T] {
	t.claim(id, "seq")
	t.emit("seq.new", "id", id, "kind", kind, "of", of)
	return seq[T]{t: t, id: id}
}

func ofGraph(what string, of []string) any {
	if len(of) == 0 {
		return nil
	}
	return optional(what, of, "")
}

// Len returns the number of items.
func (s *seq[T]) Len() int { return len(s.items) }

// Empty reports whether there are no items.
func (s *seq[T]) Empty() bool { return len(s.items) == 0 }

// Queue is first in, first out.
type Queue[T Item] struct{ seq[T] }

// Queue makes a queue of integers. of, if given, names the graph or grid whose nodes or cells
// the values are, so the panel shows "B" or "(2, 3)" rather than a number: t.Queue("queue", "g").
func (t *Tracer) Queue(id string, of ...string) *Queue[int] {
	return &Queue[int]{newSeq[int](t, id, "queue", ofGraph("Queue", of))}
}

// SymbolQueue makes a queue of short strings, such as the names of processes waiting to run.
func (t *Tracer) SymbolQueue(id string) *Queue[string] {
	return &Queue[string]{newSeq[string](t, id, "queue", nil)}
}

// Push adds a value at the back.
func (q *Queue[T]) Push(value T) {
	q.items = append(q.items, value)
	q.t.emit("seq.push_back", "id", q.id, "value", value)
}

// Pop removes and returns the value at the front.
func (q *Queue[T]) Pop() T {
	value := q.items[0]
	q.items = q.items[1:]
	q.t.emit("seq.pop_front", "id", q.id)
	return value
}

// Front returns the value at the front, untraced.
func (q *Queue[T]) Front() T { return q.items[0] }

// Stack is last in, first out.
type Stack[T Item] struct{ seq[T] }

// Stack makes a stack of integers, with of as for Queue.
func (t *Tracer) Stack(id string, of ...string) *Stack[int] {
	return &Stack[int]{newSeq[int](t, id, "stack", ofGraph("Stack", of))}
}

// SymbolStack makes a stack of short strings, such as the operators of an expression parser.
func (t *Tracer) SymbolStack(id string) *Stack[string] {
	return &Stack[string]{newSeq[string](t, id, "stack", nil)}
}

// Push puts a value on top.
func (s *Stack[T]) Push(value T) {
	s.items = append(s.items, value)
	s.t.emit("seq.push_back", "id", s.id, "value", value)
}

// Pop removes and returns the value on top.
func (s *Stack[T]) Pop() T {
	value := s.items[len(s.items)-1]
	s.items = s.items[:len(s.items)-1]
	s.t.emit("seq.pop_back", "id", s.id)
	return value
}

// Top returns the value on top, untraced.
func (s *Stack[T]) Top() T { return s.items[len(s.items)-1] }

// List only grows, to show output that accumulates, such as a visiting order.
type List[T Item] struct{ seq[T] }

// List makes a list of integers, with of as for Queue.
func (t *Tracer) List(id string, of ...string) *List[int] {
	return &List[int]{newSeq[int](t, id, "list", ofGraph("List", of))}
}

// SymbolList makes a list of short strings, such as words in the order they were found.
func (t *Tracer) SymbolList(id string) *List[string] {
	return &List[string]{newSeq[string](t, id, "list", nil)}
}

// Append adds a value at the end.
func (l *List[T]) Append(value T) {
	l.items = append(l.items, value)
	l.t.emit("seq.push_back", "id", l.id, "value", value)
}

// Get returns item i, untraced.
func (l *List[T]) Get(i int) T { return l.items[i] }

// Values returns a copy of the items, untraced.
func (l *List[T]) Values() []T { return slices.Clone(l.items) }

// PriorityQueue always pops the value with the smallest priority. Ties go to the smaller value
// (strings by character code), then to the earlier push, as in every language.
type PriorityQueue[T Item] struct {
	seq[T]
	priorities []float64
}

// PriorityQueue makes a priority queue of integers, with of as for Queue.
func (t *Tracer) PriorityQueue(id string, of ...string) *PriorityQueue[int] {
	return &PriorityQueue[int]{seq: newSeq[int](t, id, "priority", ofGraph("PriorityQueue", of))}
}

// SymbolPriorityQueue makes a priority queue of short strings, such as jobs by deadline.
func (t *Tracer) SymbolPriorityQueue(id string) *PriorityQueue[string] {
	return &PriorityQueue[string]{seq: newSeq[string](t, id, "priority", nil)}
}

// Push inserts a value after every item with a smaller priority, or the same priority and a
// value no larger.
func (q *PriorityQueue[T]) Push(value T, priority float64) {
	i := 0
	for i < len(q.items) && (q.priorities[i] < priority || (q.priorities[i] == priority && cmp.Compare(q.items[i], value) <= 0)) {
		i++
	}
	q.items = slices.Insert(q.items, i, value)
	q.priorities = slices.Insert(q.priorities, i, priority)
	q.t.emit("seq.insert", "id", q.id, "i", i, "value", value, "priority", priority)
}

// Pop removes and returns the value with the smallest priority.
func (q *PriorityQueue[T]) Pop() T {
	value := q.items[0]
	q.items = q.items[1:]
	q.priorities = q.priorities[1:]
	q.t.emit("seq.pop_front", "id", q.id)
	return value
}

// MinPriority returns the smallest priority, untraced.
func (q *PriorityQueue[T]) MinPriority() float64 { return q.priorities[0] }

// Front returns the value with the smallest priority, untraced.
func (q *PriorityQueue[T]) Front() T { return q.items[0] }
