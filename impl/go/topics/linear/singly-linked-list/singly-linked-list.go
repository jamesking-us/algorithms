// A singly linked list: nodes that each hold a value and a link to the next node.
package singlylinkedlist

import "algoviz"

type singlyLinkedList struct {
	nodes *algoviz.Nodes
	head  *algoviz.Node
	tail  *algoviz.Node
}

func newSinglyLinkedList(t *algoviz.Tracer) *singlyLinkedList {
	return &singlyLinkedList{nodes: t.Nodes("list", "list")}
}

// pushFront adds a value at the head. Constant time.
func (l *singlyLinkedList) pushFront(value int) {
	node := l.nodes.Create(value)
	node.SetNext(l.head)
	l.head = node
	l.nodes.Pointer("head", l.head)
	if l.tail == nil {
		l.tail = node
		l.nodes.Pointer("tail", l.tail)
	}
}

// pushBack adds a value at the tail. Constant time, because the list remembers its tail.
func (l *singlyLinkedList) pushBack(value int) {
	node := l.nodes.Create(value)
	if l.tail == nil {
		l.head = node
		l.nodes.Pointer("head", l.head)
	} else {
		l.tail.SetNext(node)
	}
	l.tail = node
	l.nodes.Pointer("tail", l.tail)
}

// find returns the first node holding the value, or nil. Walks from the head.
func (l *singlyLinkedList) find(value int) *algoviz.Node {
	cur := l.head
	l.nodes.Pointer("cur", cur)
	for cur != nil && cur.Value() != value {
		cur = cur.Next()
		l.nodes.Pointer("cur", cur)
	}
	l.nodes.Drop("cur")
	return cur
}

// insertAfter inserts a value just after the first node holding target.
func (l *singlyLinkedList) insertAfter(target, value int) bool {
	node := l.find(target)
	if node == nil {
		return false
	}
	fresh := l.nodes.Create(value)
	fresh.SetNext(node.Next()) // first, so the rest of the list is never lost
	node.SetNext(fresh)
	if l.tail == node {
		l.tail = fresh
		l.nodes.Pointer("tail", l.tail)
	}
	return true
}

// remove unlinks and releases the first node holding the value.
func (l *singlyLinkedList) remove(value int) bool {
	var prev *algoviz.Node
	cur := l.head
	l.nodes.Pointer("cur", cur)
	for cur != nil && cur.Value() != value {
		prev = cur
		cur = cur.Next()
		l.nodes.Pointer("prev", prev)
		l.nodes.Pointer("cur", cur)
	}
	if cur != nil {
		if prev == nil {
			l.head = cur.Next()
			l.nodes.Pointer("head", l.head)
		} else {
			prev.SetNext(cur.Next())
		}
		if l.tail == cur {
			l.tail = prev
			l.nodes.Pointer("tail", l.tail)
		}
		l.nodes.Free(cur)
	}
	l.nodes.Drop("prev")
	l.nodes.Drop("cur")
	return cur != nil
}

// reverse reverses the list in place by turning every link around.
func (l *singlyLinkedList) reverse() {
	var prev *algoviz.Node
	cur := l.head
	l.tail = l.head
	l.nodes.Pointer("tail", l.tail)
	for cur != nil {
		l.nodes.Pointer("prev", prev)
		l.nodes.Pointer("cur", cur)
		following := cur.Next()
		cur.SetNext(prev)
		prev = cur
		cur = following
	}
	l.head = prev
	l.nodes.Pointer("head", l.head)
	l.nodes.Drop("prev")
	l.nodes.Drop("cur")
}

func apply(items *singlyLinkedList, operation algoviz.JSON) {
	switch name := operation.At(0).Str(); name {
	case "push_front":
		items.pushFront(operation.At(1).Int())
	case "push_back":
		items.pushBack(operation.At(1).Int())
	case "find":
		items.find(operation.At(1).Int())
	case "insert_after":
		items.insertAfter(operation.At(1).Int(), operation.At(2).Int())
	case "remove":
		items.remove(operation.At(1).Int())
	case "reverse":
		items.reverse()
	default:
		panic("unknown operation: " + name)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := newSinglyLinkedList(t)
	for _, operation := range input.Get("operations").Items() {
		apply(items, operation)
	}
}
