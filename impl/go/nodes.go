package algoviz

import "slices"

// Nodes is a pool of separately allocated nodes joined by named links: a linked list or a tree.
// Nodes are numbered from 0 in the order they are created.
type Nodes struct {
	t     *Tracer
	id    string
	count int
}

// Node is one node of a linked structure. Make nodes with Nodes.Create; hold them as *Node.
type Node struct {
	pool     *Nodes
	id       int
	value    int
	links    []link // in the order they were first set
	keys     []int
	children []*Node
}

type link struct {
	field string
	node  *Node
}

// Nodes makes a pool of nodes drawn as a "list" (in a row, following next) or as a "tree"
// (children below their parent).
func (t *Tracer) Nodes(id, layout string) *Nodes {
	t.claim(id, "nodes")
	t.emit("nodes.new", "id", id, "layout", layout)
	return &Nodes{t: t, id: id}
}

// Create allocates a node holding value. A label, if given, is shown instead of the value:
// nodes.Create(0, "root").
func (p *Nodes) Create(value int, label ...string) *Node {
	n := &Node{pool: p, id: p.count, value: value}
	p.count++
	var shown any
	if len(label) > 0 {
		shown = optional("Create", label, "")
	}
	p.t.emit("nodes.add", "id", p.id, "node", n.id, "value", value, "label", shown)
	return n
}

// CreateKeys allocates a node that holds several keys in order, as a B-tree node does.
func (p *Nodes) CreateKeys(keys []int) *Node {
	n := &Node{pool: p, id: p.count, keys: slices.Clone(keys)}
	p.count++
	p.t.emit("nodes.add", "id", p.id, "node", n.id, "keys", n.keys)
	return n
}

// Free releases a node: it disappears, with its links and any links to it. Call it in Go too,
// although the garbage collector reclaims the memory: it is what removes the node from the picture.
func (p *Nodes) Free(n *Node) {
	p.t.emit("nodes.free", "id", p.id, "node", n.id)
}

// Pointer shows a named reference to a node, such as "head" or "cur". A nil node shows it
// pointing at nothing.
func (p *Nodes) Pointer(name string, n *Node) {
	p.t.emit("nodes.pointer", "id", p.id, "name", name, "node", n.number())
}

// Drop stops showing a named reference.
func (p *Nodes) Drop(name string) {
	p.t.emit("nodes.drop", "id", p.id, "name", name)
}

// number is the node's number, or nil (null) for no node.
func (n *Node) number() any {
	if n == nil {
		return nil
	}
	return n.id
}

func (n *Node) emit(op string, fields ...any) {
	n.pool.t.emit(op, append([]any{"id", n.pool.id, "node", n.id}, fields...)...)
}

// ID returns the node's number, in order of creation.
func (n *Node) ID() int { return n.id }

// Value returns the node's value, recorded as a read.
func (n *Node) Value() int {
	n.emit("nodes.read")
	return n.value
}

// SetValue overwrites the node's value.
func (n *Node) SetValue(value int) {
	n.value = value
	n.emit("nodes.value", "value", value)
}

// Peek returns the node's value, untraced.
func (n *Node) Peek() int { return n.value }

// Child returns the node that link field points to, or nil. Following a link is not recorded.
func (n *Node) Child(field string) *Node {
	for _, l := range n.links {
		if l.field == field {
			return l.node
		}
	}
	return nil
}

// SetChild points link field at node, or at nothing if node is nil.
func (n *Node) SetChild(field string, node *Node) {
	found := false
	for k := range n.links {
		if n.links[k].field == field {
			n.links[k].node = node
			found = true
		}
	}
	if !found {
		n.links = append(n.links, link{field, node})
	}
	n.emit("nodes.link", "field", field, "to", node.number())
}

// Next returns the node the "next" link points to, or nil.
func (n *Node) Next() *Node { return n.Child("next") }

// Prev returns the node the "prev" link points to, or nil.
func (n *Node) Prev() *Node { return n.Child("prev") }

// Left returns the node the "left" link points to, or nil.
func (n *Node) Left() *Node { return n.Child("left") }

// Right returns the node the "right" link points to, or nil.
func (n *Node) Right() *Node { return n.Child("right") }

// Parent returns the node the "parent" link points to, or nil.
func (n *Node) Parent() *Node { return n.Child("parent") }

// SetNext points the "next" link at node (nil for nothing).
func (n *Node) SetNext(node *Node) { n.SetChild("next", node) }

// SetPrev points the "prev" link at node (nil for nothing).
func (n *Node) SetPrev(node *Node) { n.SetChild("prev", node) }

// SetLeft points the "left" link at node (nil for nothing).
func (n *Node) SetLeft(node *Node) { n.SetChild("left", node) }

// SetRight points the "right" link at node (nil for nothing).
func (n *Node) SetRight(node *Node) { n.SetChild("right", node) }

// SetParent points the "parent" link at node (nil for nothing).
func (n *Node) SetParent(node *Node) { n.SetChild("parent", node) }

// Mark gives the node a state until it is marked again.
func (n *Node) Mark(state string) { n.emit("nodes.mark", "state", state) }

// Note shows a few characters beside the node: a height, a bound, a count. "" removes them.
func (n *Node) Note(text string) { n.emit("nodes.note", "text", text) }

// Colour paints the node "red" or "black", as a red-black tree does. "" removes the paint.
func (n *Node) Colour(colour string) { n.emit("nodes.colour", "colour", colour) }

// KeyCount returns the number of keys of a node made with CreateKeys.
func (n *Node) KeyCount() int { return len(n.keys) }

// Key returns key i, recorded as a read.
func (n *Node) Key(i int) int {
	n.emit("nodes.read", "i", i)
	return n.keys[i]
}

// PeekKey returns key i, untraced.
func (n *Node) PeekKey(i int) int { return n.keys[i] }

// Keys returns a copy of the node's keys, untraced.
func (n *Node) Keys() []int { return slices.Clone(n.keys) }

// SetKeys replaces the node's keys.
func (n *Node) SetKeys(keys []int) {
	n.keys = slices.Clone(keys)
	n.emit("nodes.keys", "keys", n.keys)
}

// ChildCount returns the number of ordered children.
func (n *Node) ChildCount() int { return len(n.children) }

// ChildAt returns ordered child i. Following a link is not recorded.
func (n *Node) ChildAt(i int) *Node { return n.children[i] }

// Children returns a copy of the node's ordered children, untraced.
func (n *Node) Children() []*Node { return slices.Clone(n.children) }

// SetChildren replaces the node's ordered children. An empty list makes it a leaf.
func (n *Node) SetChildren(children []*Node) {
	n.children = slices.Clone(children)
	ids := make([]int, len(children))
	for i, child := range children {
		ids[i] = child.id
	}
	n.emit("nodes.children", "children", ids)
}
