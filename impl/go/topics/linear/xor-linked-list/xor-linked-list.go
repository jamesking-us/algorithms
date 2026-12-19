// An XOR linked list: a doubly linked list in which each node keeps one link, the address of
// the node before it xor the address of the node after it.
package xorlinkedlist

import (
	"algoviz"
	"math/bits"
	"slices"
	"strconv"
	"strings"
)

const (
	value = 0 // the rows of the memory table
	link  = 1
	null  = 0 // the address of no node
)

// xorList is a list of integers stored in a small memory of numbered cells.
//
// The node at address a keeps its value in memory[value][a] and, in memory[link][a], prev xor
// next: the addresses of its two neighbours combined into one number. Address 0 means no node,
// so the ends of the list keep the address of their only neighbour.
type xorList struct {
	t        *algoviz.Tracer
	capacity int
	width    int
	memory   *algoviz.Grid
	free     []int // the allocator hands out the first free address
	used     []bool
	head     int
	tail     int
	count    int
}

func newXorList(t *algoviz.Tracer, capacity int, addresses []int) *xorList {
	l := &xorList{t: t, capacity: capacity, width: max(4, bits.Len(uint(capacity))), head: null, tail: null}
	var labels []string
	for a := 1; a <= capacity; a++ {
		labels = append(labels, strconv.Itoa(a))
	}
	l.memory = t.Table("memory", []string{"value", "link"}, labels)
	l.free = slices.Clone(addresses)
	l.used = make([]bool, capacity+1)
	t.Legend("active", "Current node")
	t.Legend("visited", "Passed")
	return l
}

// binary is x written in width binary digits.
func binary(x, width int) string {
	var digits strings.Builder
	for k := width - 1; k >= 0; k-- {
		if (x>>k)&1 == 1 {
			digits.WriteByte('1')
		} else {
			digits.WriteByte('0')
		}
	}
	return digits.String()
}

func (l *xorList) allocate() int {
	address := l.free[0]
	l.free = l.free[1:]
	l.used[address] = true
	return address
}

func (l *xorList) release(address int) {
	l.memory.Clear(value, address-1)
	l.memory.Clear(link, address-1)
	l.used[address] = false
	l.free = slices.Insert(l.free, 0, address)
}

func (l *xorList) showEnds() {
	l.t.Set("relink", nil)
	l.t.Set("head", l.head)
	l.t.Set("tail", l.tail)
}

// relink replaces neighbour old by fresh in the link at address: link xor old xor fresh.
func (l *xorList) relink(address, old, fresh int) {
	current := l.memory.Get(link, address-1)
	w := l.width
	changed := current ^ old ^ fresh
	l.t.Set("relink", binary(current, w)+" xor "+binary(old, w)+" xor "+binary(fresh, w)+" = "+binary(changed, w))
	l.memory.Set(link, address-1, changed)
}

// pushFront adds a value before the head. It returns false if memory is full.
func (l *xorList) pushFront(v int) bool {
	if len(l.free) == 0 {
		l.t.Note("No free address: memory is full")
		return false
	}
	address := l.allocate()
	l.memory.Set(value, address-1, v)
	l.memory.Set(link, address-1, null^l.head) // no node before it, the old head after it
	if l.head != null {
		l.relink(l.head, null, address) // the old head's prev was 0 and is now the new node
	} else {
		l.tail = address
	}
	l.head = address
	l.count++
	l.showEnds()
	return true
}

// pushBack adds a value after the tail. It returns false if memory is full.
func (l *xorList) pushBack(v int) bool {
	if len(l.free) == 0 {
		l.t.Note("No free address: memory is full")
		return false
	}
	address := l.allocate()
	l.memory.Set(value, address-1, v)
	l.memory.Set(link, address-1, l.tail^null) // the old tail before it, no node after it
	if l.tail != null {
		l.relink(l.tail, null, address) // the old tail's next was 0 and is now the new node
	} else {
		l.head = address
	}
	l.tail = address
	l.count++
	l.showEnds()
	return true
}

// popFront removes the head and returns its value, and false if the list is empty.
func (l *xorList) popFront() (int, bool) {
	if l.head == null {
		l.t.Note("The list is empty")
		return 0, false
	}
	address := l.head
	v := l.memory.Get(value, address-1)
	after := l.memory.Get(link, address-1) ^ null // the head has no node before it
	if after != null {
		l.relink(after, address, null)
	} else {
		l.tail = null
	}
	l.head = after
	l.release(address)
	l.count--
	l.showEnds()
	return v, true
}

// popBack removes the tail and returns its value, and false if the list is empty.
func (l *xorList) popBack() (int, bool) {
	if l.tail == null {
		l.t.Note("The list is empty")
		return 0, false
	}
	address := l.tail
	v := l.memory.Get(value, address-1)
	before := l.memory.Get(link, address-1) ^ null // the tail has no node after it
	if before != null {
		l.relink(before, address, null)
	} else {
		l.head = null
	}
	l.tail = before
	l.release(address)
	l.count--
	l.showEnds()
	return v, true
}

// walk returns the values met going from cur away from its neighbour prev, to the end of the list.
//
// At each node the address ahead is prev xor link: knowing where we came from cancels it out of
// the link and leaves where we go next.
func (l *xorList) walk(prev, cur int) []int {
	var values []int
	var passed []int
	var shown strings.Builder
	steps := 0
	for cur != null && steps < l.count {
		if cur > l.capacity || !l.used[cur] {
			l.t.Note("Address " + strconv.Itoa(cur) + " holds no node: the two addresses were not neighbours")
			break
		}
		l.t.Set("prev", prev)
		l.t.Set("cur", cur)
		l.memory.Mark(value, cur-1, "active")
		values = append(values, l.memory.Get(value, cur-1))
		if len(values) > 1 {
			shown.WriteString(" ")
		}
		shown.WriteString(strconv.Itoa(values[len(values)-1]))
		l.t.Set("values", shown.String())
		current := l.memory.Get(link, cur-1)
		ahead := prev ^ current
		w := l.width
		l.t.Set("next", "prev xor link = "+binary(prev, w)+" xor "+binary(current, w)+" = "+binary(ahead, w)+
			" = "+strconv.Itoa(ahead))
		l.memory.Mark(value, cur-1, "visited")
		passed = append(passed, cur)
		prev = cur
		cur = ahead
		steps++
	}
	for _, address := range passed {
		l.memory.Mark(value, address-1, "idle")
	}
	for _, name := range []string{"prev", "cur", "next"} {
		l.t.Set(name, nil)
	}
	return values
}

// forward walks head to tail: start at the head, with 0 as the node before it.
func (l *xorList) forward() []int {
	l.t.Note("Forward: start at the head, whose previous address is 0")
	return l.walk(null, l.head)
}

// backward walks tail to head: the same walk, started from the other end.
func (l *xorList) backward() []int {
	l.t.Note("Backward: the same steps, starting at the tail with 0 as the node after it")
	return l.walk(null, l.tail)
}

// start tries to walk from one address alone. Its link mixes two unknown addresses.
func (l *xorList) start(address int) {
	if address > l.capacity || !l.used[address] {
		l.t.Note("Address " + strconv.Itoa(address) + " holds no node")
		return
	}
	l.memory.Mark(value, address-1, "active")
	current := l.memory.Get(link, address-1)
	w := l.width
	var shown strings.Builder
	shown.WriteString(binary(current, w))
	pairs := 0
	for a := 0; a < 1<<w; a++ {
		b := a ^ current
		if a <= b && pairs < 4 {
			shown.WriteString(" = " + binary(a, w) + " xor " + binary(b, w))
			pairs++
		}
	}
	l.t.Set("link", shown.String())
	l.t.Note("Only address " + strconv.Itoa(address) + ": its link " + strconv.Itoa(current) +
		" is prev xor next, one number for two unknowns, so neither neighbour can be found")
	l.memory.Mark(value, address-1, "idle")
	l.t.Set("link", nil)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := newXorList(t, input.Get("capacity").Int(), input.Get("addresses").Ints())
	for _, operation := range input.Get("operations").Items() {
		switch name := operation.At(0).Str(); name {
		case "push_front":
			items.pushFront(operation.At(1).Int())
		case "push_back":
			items.pushBack(operation.At(1).Int())
		case "pop_front":
			items.popFront()
		case "pop_back":
			items.popBack()
		case "forward":
			items.forward()
		case "backward":
			items.backward()
		case "start":
			items.start(operation.At(1).Int())
		case "walk":
			items.walk(operation.At(1).Int(), operation.At(2).Int())
		default:
			panic("unknown operation: " + name)
		}
	}
}
