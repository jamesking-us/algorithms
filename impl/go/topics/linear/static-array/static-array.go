// A static array: a block of slots of fixed capacity, of which the first `size` hold values.
package staticarray

import (
	"algoviz"
	"strconv"
)

type staticArray struct {
	t     *algoviz.Tracer
	items *algoviz.Array
	size  int
}

func newStaticArray(t *algoviz.Tracer, capacity int, values []int) *staticArray {
	slots := make([]int, capacity)
	copy(slots, values)
	s := &staticArray{t: t, items: t.Array("items", slots), size: len(values)}
	s.items.Range("in use", 0, s.size-1)
	t.Set("size", s.size)
	return s
}

// get returns the value at an index, and false if no value is there. One step, wherever it is.
func (s *staticArray) get(index int) (int, bool) {
	if index < 0 || index >= s.size {
		s.t.Note("Index " + strconv.Itoa(index) + " is out of range: get refused")
		return 0, false
	}
	return s.items.Get(index), true
}

// insert inserts a value at an index. Every value from there on moves one slot right.
func (s *staticArray) insert(index, value int) bool {
	if s.size == s.items.Len() {
		s.t.Note("The array is full: insert refused")
		return false
	}
	if index < 0 || index > s.size {
		s.t.Note("Index " + strconv.Itoa(index) + " is out of range: insert refused")
		return false
	}
	s.items.Pointer("index", index)
	for i := s.size; i > index; i-- { // from the right, so nothing is overwritten
		moved := s.items.Get(i - 1)
		s.items.Set(i, moved)
	}
	s.items.Set(index, value)
	s.size++
	s.items.Range("in use", 0, s.size-1)
	s.t.Set("size", s.size)
	s.items.Pointer("index", -1)
	return true
}

// remove removes the value at an index and returns it. Every value after it moves one slot left.
func (s *staticArray) remove(index int) (int, bool) {
	if index < 0 || index >= s.size {
		s.t.Note("Index " + strconv.Itoa(index) + " is out of range: remove refused")
		return 0, false
	}
	s.items.Pointer("index", index)
	removed := s.items.Get(index)
	for i := index; i < s.size-1; i++ {
		moved := s.items.Get(i + 1)
		s.items.Set(i, moved)
	}
	s.size-- // the last slot keeps its old value, but it is no longer in use
	s.items.Range("in use", 0, s.size-1)
	s.t.Set("size", s.size)
	s.items.Pointer("index", -1)
	return removed, true
}

func apply(array *staticArray, operation algoviz.JSON) {
	switch name := operation.At(0).Str(); name {
	case "get":
		array.get(operation.At(1).Int())
	case "insert":
		array.insert(operation.At(1).Int(), operation.At(2).Int())
	case "remove":
		array.remove(operation.At(1).Int())
	default:
		panic("unknown operation: " + name)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	array := newStaticArray(t, input.Get("capacity").Int(), input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		apply(array, operation)
	}
}
