// Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
// splits in two when a value is inserted into it; a node less than half full after a deletion borrows
// from or merges with the next one.
package unrolledlinkedlist

import (
	"algoviz"
	"slices"
	"strconv"
	"strings"
)

// unrolledList is nodes in a chain, each holding between capacity / 2 and capacity values in order.
//
// Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
// with the values themselves in its note: the count is what a search reads to skip the node.
type unrolledList struct {
	t        *algoviz.Tracer
	capacity int
	half     int // the fewest values a node other than the last should hold
	nodes    *algoviz.Nodes
	values   [][]int // values[node.ID()]: the array the node holds
	head     *algoviz.Node
	size     int
}

func newUnrolledList(t *algoviz.Tracer, capacity int) *unrolledList {
	return &unrolledList{t: t, capacity: capacity, half: capacity / 2, nodes: t.Nodes("list", "list")}
}

// spell is a node's values as its note shows them.
func spell(values []int) string {
	parts := make([]string, len(values))
	for i, v := range values {
		parts[i] = strconv.Itoa(v)
	}
	return strings.Join(parts, " ")
}

// create makes a new node holding held, not yet linked in.
func (l *unrolledList) create(held []int) *algoviz.Node {
	node := l.nodes.Create(len(held))
	l.values = append(l.values, slices.Clone(held))
	node.Note(spell(held))
	return node
}

// store replaces the values node holds, and its count.
func (l *unrolledList) store(node *algoviz.Node, held []int) {
	l.values[node.ID()] = slices.Clone(held)
	node.SetValue(len(held))
	node.Note(spell(held))
}

// find returns the node that holds position index, the node before it, and the position inside it.
//
// Whole nodes are skipped by their counts: no value in them is read. An index equal to the size
// finds the end of the last node.
func (l *unrolledList) find(index int) (before, node *algoviz.Node, inside int) {
	node = l.head
	l.nodes.Pointer("cur", node)
	count := node.Value()
	for index > count || (index == count && node.Next() != nil) {
		index -= count
		before = node
		node = node.Next()
		l.nodes.Pointer("cur", node)
		l.t.Set("index", index)
		count = node.Value()
	}
	return before, node, index
}

// insert puts value in at position index, splitting the node first if it is full.
func (l *unrolledList) insert(index, value int) {
	l.t.Set("index", index)
	if l.head == nil {
		l.head = l.create([]int{value})
		l.nodes.Pointer("head", l.head)
		l.size++
		return
	}
	_, node, i := l.find(index)
	if len(l.values[node.ID()]) == l.capacity {
		// Full: the upper half of its values moves to a new node after it.
		full := l.values[node.ID()]
		added := l.create(full[l.half:])
		added.SetNext(node.Next())
		node.SetNext(added)
		l.store(node, full[:l.half])
		if i > l.half {
			node = added
			i -= l.half
			l.nodes.Pointer("cur", node)
		}
	}
	held := slices.Insert(slices.Clone(l.values[node.ID()]), i, value)
	l.store(node, held)
	l.size++
	l.nodes.Drop("cur")
}

// remove takes out the value at position index. A node left less than half full borrows a value
// from the next node, or, if that one has none to spare, takes all of its values and frees it.
func (l *unrolledList) remove(index int) int {
	l.t.Set("index", index)
	before, node, inside := l.find(index)
	held := slices.Clone(l.values[node.ID()])
	value := held[inside]
	held = slices.Delete(held, inside, inside+1)
	l.store(node, held)
	l.size--
	following := node.Next()
	if len(held) < l.half && following != nil {
		more := l.values[following.ID()]
		if len(more) > l.half {
			// Borrow: the next node's first value moves to the end of this one.
			held = append(held, more[0])
			l.store(node, held)
			l.store(following, more[1:])
		} else {
			// Merge: both fit in one node.
			held = append(held, more...)
			l.store(node, held)
			node.SetNext(following.Next())
			l.nodes.Free(following)
		}
	} else if len(held) == 0 {
		// The last node is empty: unlink it.
		if before == nil {
			l.head = nil
			l.nodes.Pointer("head", nil)
		} else {
			before.SetNext(nil)
		}
		l.nodes.Free(node)
	}
	l.nodes.Drop("cur")
	return value
}

// get returns the value at position index: skip whole nodes, then look inside one.
func (l *unrolledList) get(index int) int {
	l.t.Set("index", index)
	_, node, inside := l.find(index)
	value := l.values[node.ID()][inside]
	l.nodes.Drop("cur")
	return value
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := newUnrolledList(t, input.Get("capacity").Int())
	t.Set("size", 0)
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		if name == "append" {
			items.insert(items.size, operation.At(1).Int())
		} else if name == "insert" {
			items.insert(min(operation.At(1).Int(), items.size), operation.At(2).Int())
		} else if name == "remove" {
			if operation.At(1).Int() < items.size {
				items.remove(operation.At(1).Int())
			}
		} else if operation.At(1).Int() < items.size {
			position := operation.At(1).Int()
			value := items.get(position)
			t.Note("Position " + strconv.Itoa(position) + " holds " + strconv.Itoa(value))
		}
		t.Set("size", items.size)
	}
}
