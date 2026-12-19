// A persistent linked list: an update never changes a node. It copies the nodes from the head
// down to the change and shares everything after it, so every earlier version stays intact.
package persistentlist

import (
	"algoviz"
	"strconv"
	"strings"
)

const rest = "rest" // the link from a node to the rest of its list

// persistentList is every version of a list of integers. A version is nothing but the node it
// starts at.
//
// Nodes are never changed once they are linked into a version. Setting, inserting or removing at
// position i copies the i nodes before it and links the last copy to nodes that are already
// there, which the new version then shares with the old one.
type persistentList struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	heads  []*algoviz.Node
	marked []*algoviz.Node // nodes the last operation marked
}

func newPersistentList(t *algoviz.Tracer, values []int) *persistentList {
	p := &persistentList{t: t, nodes: t.Nodes("versions", "tree")}
	t.Legend("frontier", "New copy")
	t.Legend("tree", "Shared")
	var head *algoviz.Node
	for k := len(values) - 1; k >= 0; k-- { // build from the back, each node in front of the last
		node := p.nodes.Create(values[k])
		if head != nil {
			node.SetChild(rest, head)
		}
		head = node
	}
	p.addVersion(head)
	return p
}

// copying says how many nodes come before position index, and so must be copied.
func copying(index int) string {
	if index == 0 {
		return "no node before it, so nothing to copy"
	}
	if index == 1 {
		return "copy the node before it"
	}
	return "copy the " + strconv.Itoa(index) + " nodes before it"
}

// count is the number of versions.
func (p *persistentList) count() int {
	return len(p.heads)
}

// length is the number of nodes in a version, untraced.
func (p *persistentList) length(version int) int {
	length := 0
	for node := p.heads[version]; node != nil; node = node.Child(rest) {
		length++
	}
	return length
}

// copyPrefix copies the first index nodes of a version, linked in the same order. It returns the
// first and last copies made, and the old node at the position where copying stopped.
func (p *persistentList) copyPrefix(version, index int) (first, last, old *algoviz.Node) {
	p.clearMarks()
	old = p.heads[version]
	p.nodes.Pointer("old", old)
	for k := 0; k < index; k++ {
		value := old.Value()
		copied := p.nodes.Create(value)
		p.mark(copied, "frontier")
		if last == nil {
			first = copied
		} else {
			last.SetChild(rest, copied)
		}
		last = copied
		old = old.Child(rest)
		p.nodes.Pointer("old", old)
	}
	return first, last, old
}

// join links the copied nodes to shared, which the new version shares. It returns its first node.
func (p *persistentList) join(first, last, shared *algoviz.Node) *algoviz.Node {
	p.nodes.Drop("old")
	if shared != nil {
		p.mark(shared, "tree")
	}
	if last == nil {
		return shared
	}
	if shared != nil {
		last.SetChild(rest, shared)
	}
	return first
}

func (p *persistentList) noPosition(version, index int) {
	p.t.Note("v" + strconv.Itoa(version) + " has no position " + strconv.Itoa(index))
}

// set makes a new version with position index holding value. It returns its number, or -1.
func (p *persistentList) set(version, index, value int) int {
	if index >= p.length(version) {
		p.noPosition(version, index)
		return -1
	}
	p.t.Note("Set position " + strconv.Itoa(index) + " of v" + strconv.Itoa(version) + " to " + strconv.Itoa(value) + ": " + copying(index))
	first, last, old := p.copyPrefix(version, index)
	fresh := p.nodes.Create(value)
	p.mark(fresh, "frontier")
	if last == nil {
		first = fresh
	} else {
		last.SetChild(rest, fresh)
	}
	return p.addVersion(p.join(first, fresh, old.Child(rest)))
}

// insert makes a new version with value inserted before position index. It returns its number, or -1.
func (p *persistentList) insert(version, index, value int) int {
	if index > p.length(version) {
		p.noPosition(version, index)
		return -1
	}
	p.t.Note("Insert " + strconv.Itoa(value) + " at position " + strconv.Itoa(index) + " of v" + strconv.Itoa(version) + ": " + copying(index))
	first, last, old := p.copyPrefix(version, index)
	fresh := p.nodes.Create(value)
	p.mark(fresh, "frontier")
	if last == nil {
		first = fresh
	} else {
		last.SetChild(rest, fresh)
	}
	return p.addVersion(p.join(first, fresh, old))
}

// remove makes a new version without position index. It returns its number, or -1.
func (p *persistentList) remove(version, index int) int {
	if index >= p.length(version) {
		p.noPosition(version, index)
		return -1
	}
	p.t.Note("Remove position " + strconv.Itoa(index) + " of v" + strconv.Itoa(version) + ": " + copying(index))
	first, last, old := p.copyPrefix(version, index)
	return p.addVersion(p.join(first, last, old.Child(rest)))
}

// get returns the value at position index of a version, and false if there is none: a walk from
// that version's first node.
func (p *persistentList) get(version, index int) (int, bool) {
	p.clearMarks()
	node := p.heads[version]
	p.nodes.Pointer("cur", node)
	for k := 0; k < index; k++ {
		if node == nil {
			break
		}
		node = node.Child(rest)
		p.nodes.Pointer("cur", node)
	}
	if node == nil {
		p.nodes.Drop("cur")
		p.noPosition(version, index)
		return 0, false
	}
	value := node.Value()
	p.mark(node, "path")
	p.nodes.Drop("cur")
	p.t.Note("Position " + strconv.Itoa(index) + " of v" + strconv.Itoa(version) + " holds " + strconv.Itoa(value))
	return value, true
}

// values returns a version's values from the front, untraced.
func (p *persistentList) values(version int) []int {
	var found []int
	for node := p.heads[version]; node != nil; node = node.Child(rest) {
		found = append(found, node.Peek())
	}
	return found
}

func (p *persistentList) addVersion(head *algoviz.Node) int {
	number := len(p.heads)
	p.heads = append(p.heads, head)
	if head != nil {
		// Name the versions that start at this node beside it.
		var names []string
		for v, other := range p.heads {
			if other != nil && other.ID() == head.ID() {
				names = append(names, "v"+strconv.Itoa(v))
			}
		}
		head.Note(strings.Join(names, " "))
	}
	var shown []string
	for _, value := range p.values(number) {
		shown = append(shown, strconv.Itoa(value))
	}
	if len(shown) > 0 {
		p.t.Set("v"+strconv.Itoa(number), strings.Join(shown, " "))
	} else {
		p.t.Set("v"+strconv.Itoa(number), "empty")
	}
	return number
}

func (p *persistentList) mark(node *algoviz.Node, state string) {
	node.Mark(state)
	p.marked = append(p.marked, node)
}

func (p *persistentList) clearMarks() {
	for _, node := range p.marked {
		node.Mark("idle")
	}
	p.marked = p.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	lists := newPersistentList(t, input.Get("values").Ints())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		version := operation.At(1).Int()
		if version >= lists.count() {
			t.Note("There is no v" + strconv.Itoa(version))
			continue
		}
		switch name {
		case "set":
			lists.set(version, operation.At(2).Int(), operation.At(3).Int())
		case "insert":
			lists.insert(version, operation.At(2).Int(), operation.At(3).Int())
		case "remove":
			lists.remove(version, operation.At(2).Int())
		case "push_front":
			lists.insert(version, 0, operation.At(2).Int())
		case "pop_front":
			lists.remove(version, 0)
		case "get":
			lists.get(version, operation.At(2).Int())
		default:
			panic("unknown operation: " + name)
		}
	}
}
