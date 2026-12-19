// A doubly linked list: nodes that each hold a value and links to both neighbours.
package doublylinkedlist

import "algoviz"

type doublyLinkedList struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	head  *algoviz.Node
	tail  *algoviz.Node
}

func newDoublyLinkedList(t *algoviz.Tracer) *doublyLinkedList {
	return &doublyLinkedList{t: t, nodes: t.Nodes("list", "list")}
}

// pushFront adds a value at the head. Constant time.
func (l *doublyLinkedList) pushFront(value int) {
	node := l.nodes.Create(value)
	if l.head == nil {
		l.tail = node
		l.nodes.Pointer("tail", l.tail)
	} else {
		node.SetNext(l.head) // the new node's own link first
		l.head.SetPrev(node)
	}
	l.head = node
	l.nodes.Pointer("head", l.head)
}

// pushBack adds a value at the tail. Constant time.
func (l *doublyLinkedList) pushBack(value int) {
	node := l.nodes.Create(value)
	if l.tail == nil {
		l.head = node
		l.nodes.Pointer("head", l.head)
	} else {
		node.SetPrev(l.tail) // the new node's own link first
		l.tail.SetNext(node)
	}
	l.tail = node
	l.nodes.Pointer("tail", l.tail)
}

// popFront removes the head and returns its value, and false if the list is empty. Constant time.
func (l *doublyLinkedList) popFront() (int, bool) {
	node := l.head
	if node == nil {
		l.t.Note("The list is empty: nothing to pop")
		return 0, false
	}
	value := node.Value()
	l.unlink(node)
	return value, true
}

// popBack removes the tail and returns its value, and false if the list is empty. Constant time.
func (l *doublyLinkedList) popBack() (int, bool) {
	node := l.tail
	if node == nil {
		l.t.Note("The list is empty: nothing to pop")
		return 0, false
	}
	value := node.Value()
	l.unlink(node)
	return value, true
}

// find walks from the head to the first node holding the value. Leaves cur showing.
func (l *doublyLinkedList) find(value int) *algoviz.Node {
	cur := l.head
	l.nodes.Pointer("cur", cur)
	for cur != nil && cur.Value() != value {
		cur = cur.Next()
		l.nodes.Pointer("cur", cur)
	}
	return cur
}

// insertAfter inserts a value just after the first node holding target.
func (l *doublyLinkedList) insertAfter(target, value int) bool {
	node := l.find(target)
	if node != nil {
		fresh := l.nodes.Create(value)
		after := node.Next()
		fresh.SetPrev(node)  // the new node's two links first:
		fresh.SetNext(after) // so far nothing in the list has changed
		node.SetNext(fresh)
		if after == nil {
			l.tail = fresh
			l.nodes.Pointer("tail", l.tail)
		} else {
			after.SetPrev(fresh)
		}
	}
	l.nodes.Drop("cur")
	return node != nil
}

// remove unlinks and releases the first node holding the value.
func (l *doublyLinkedList) remove(value int) bool {
	node := l.find(value)
	if node != nil {
		l.unlink(node)
	}
	l.nodes.Drop("cur")
	return node != nil
}

// unlink takes a node out of the list. It knows both neighbours, so nothing is searched for.
func (l *doublyLinkedList) unlink(node *algoviz.Node) {
	before := node.Prev()
	after := node.Next()
	if before == nil {
		l.head = after
		l.nodes.Pointer("head", l.head)
	} else {
		before.SetNext(after)
	}
	if after == nil {
		l.tail = before
		l.nodes.Pointer("tail", l.tail)
	} else {
		after.SetPrev(before)
	}
	l.nodes.Free(node)
}

func apply(items *doublyLinkedList, operation algoviz.JSON) {
	switch name := operation.At(0).Str(); name {
	case "push_front":
		items.pushFront(operation.At(1).Int())
	case "push_back":
		items.pushBack(operation.At(1).Int())
	case "pop_front":
		items.popFront()
	case "pop_back":
		items.popBack()
	case "insert_after":
		items.insertAfter(operation.At(1).Int(), operation.At(2).Int())
	case "remove":
		items.remove(operation.At(1).Int())
	default:
		panic("unknown operation: " + name)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := newDoublyLinkedList(t)
	for _, operation := range input.Get("operations").Items() {
		apply(items, operation)
	}
}
