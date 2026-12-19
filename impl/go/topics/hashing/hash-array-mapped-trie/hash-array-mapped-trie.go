// Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
// level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
// and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
// filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
// and shares everything else, so an older version stays valid for as long as its root is kept.
package hasharraymappedtrie

import (
	"algoviz"
	"slices"
	"strconv"
	"strings"
)

const (
	bitsPerLevel = 2 // hash bits used per level
	fan          = 4 // slots per node: two bits choose one of four
	levels       = 4 // the 8-bit hash is used up after four levels
)

// The kinds of node.
const (
	branchKind = iota
	leafKind
	clashKind
)

// fnv1a is the 32-bit FNV-1a hash of an ASCII string.
func fnv1a(text string) int {
	h := 2166136261
	for i := 0; i < len(text); i++ {
		h ^= int(text[i])
		h = h * 16777619 % 4294967296
	}
	return h
}

// shortHash is the low eight bits of the hash: short, so that a path can be read and full
// collisions are easy to find.
func shortHash(key string) int {
	return fnv1a(key) % 256
}

// slotOf is the two bits of the hash that choose a slot at this level: the lowest pair at the root.
func slotOf(h, level int) int {
	return (h >> (bitsPerLevel * level)) % fan
}

// popcount is how many bits are 1.
func popcount(bits int) int {
	count := 0
	rest := bits
	for rest > 0 {
		count += rest % 2
		rest /= 2
	}
	return count
}

// bitmapText is the bitmap as four digits, slot 0 on the left, in the order the children are drawn.
func bitmapText(bitmap int) string {
	var text strings.Builder
	for slot := 0; slot < fan; slot++ {
		if bitmap>>slot&1 != 0 {
			text.WriteByte('1')
		} else {
			text.WriteByte('0')
		}
	}
	return text.String()
}

// slotsText is the slots a hash chooses, level by level.
func slotsText(h int) string {
	var text strings.Builder
	for level := 0; level < levels; level++ {
		if level > 0 {
			text.WriteByte('-')
		}
		text.WriteString(strconv.Itoa(slotOf(h, level)))
	}
	return text.String()
}

// hamt is a map from short strings to integers, with every saved version still readable.
type hamt struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	kind   []int // by node number
	bitmap []int
	key    []string
	marked []*algoviz.Node
	saved  []*algoviz.Node // the roots of the versions that are kept
	root   *algoviz.Node
}

func newHamt(t *algoviz.Tracer) *hamt {
	h := &hamt{t: t, nodes: t.Nodes("trie", "tree")}
	h.root = h.branch(0, nil)
	h.nodes.Pointer("root", h.root)
	return h
}

func (h *hamt) enrol(node *algoviz.Node, nodeKind, nodeBitmap int, nodeKey string) *algoviz.Node {
	h.kind = append(h.kind, nodeKind)
	h.bitmap = append(h.bitmap, nodeBitmap)
	h.key = append(h.key, nodeKey)
	h.mark(node, "frontier")
	return node
}

// branch makes a new node with a child for each 1 in the bitmap, in slot order.
func (h *hamt) branch(bits int, children []*algoviz.Node) *algoviz.Node {
	node := h.nodes.Create(bits, bitmapText(bits))
	node.SetChildren(children)
	return h.enrol(node, branchKind, bits, "")
}

func (h *hamt) leaf(name string, value int) *algoviz.Node {
	node := h.nodes.Create(value, name)
	node.Note(strconv.Itoa(value))
	return h.enrol(node, leafKind, 0, name)
}

// clash makes a node for keys whose whole hashes are equal: a plain list, searched key by key.
func (h *hamt) clash(entries []*algoviz.Node) *algoviz.Node {
	node := h.nodes.Create(0, "same")
	node.SetChildren(entries)
	return h.enrol(node, clashKind, 0, "")
}

// insert makes a new version in which the key maps to the value. The old root is untouched.
func (h *hamt) insert(name string, value int) {
	h.clearMarks()
	old := h.root
	firstNew := len(h.kind) // nodes numbered from here on are made by this insert
	h.root = h.put(old, name, value, shortHash(name), 0)
	h.nodes.Pointer("root", h.root)
	h.release(old)
	if slices.Contains(h.saved, old) {
		for _, copied := range slices.Clone(h.marked) {
			for _, child := range copied.Children() {
				if child.ID() < firstNew {
					h.mark(child, "tree") // the old version has this subtree too
				}
			}
		}
	}
}

// put returns a copy of the branch node, which is at level, with the key added or replaced below it.
func (h *hamt) put(node *algoviz.Node, name string, value, hash, level int) *algoviz.Node {
	bits := h.bitmap[node.ID()]
	bit := 1 << slotOf(hash, level)
	index := popcount(bits & (bit - 1)) // the filled slots before this one
	children := node.Children()
	if bits&bit == 0 {
		children = slices.Insert(children, index, h.leaf(name, value))
		return h.branch(bits|bit, children)
	}
	child := children[index]
	if h.kind[child.ID()] == branchKind {
		children[index] = h.put(child, name, value, hash, level+1)
	} else if h.kind[child.ID()] == leafKind {
		added := h.leaf(name, value)
		if h.key[child.ID()] == name {
			children[index] = added
		} else {
			children[index] = h.split(child, added, level+1)
		}
	} else {
		var entries []*algoviz.Node
		for _, entry := range child.Children() {
			if h.key[entry.ID()] != name {
				entries = append(entries, entry)
			}
		}
		entries = append(entries, h.leaf(name, value))
		children[index] = h.clash(entries)
	}
	return h.branch(bits, children)
}

// split makes a subtree for two leaves whose hashes agree on every level above level: branch
// until they part.
func (h *hamt) split(old, fresh *algoviz.Node, level int) *algoviz.Node {
	if level == levels {
		return h.clash([]*algoviz.Node{old, fresh})
	}
	a := slotOf(shortHash(h.key[old.ID()]), level)
	b := slotOf(shortHash(h.key[fresh.ID()]), level)
	if a == b {
		below := h.split(old, fresh, level+1)
		return h.branch(1<<a, []*algoviz.Node{below})
	}
	if a < b {
		return h.branch((1<<a)|(1<<b), []*algoviz.Node{old, fresh})
	}
	return h.branch((1<<a)|(1<<b), []*algoviz.Node{fresh, old})
}

// save keeps the current version. It returns its number, counting from 1.
func (h *hamt) save() int {
	h.saved = append(h.saved, h.root)
	h.nodes.Pointer("v"+strconv.Itoa(len(h.saved)), h.root)
	return len(h.saved)
}

func reach(node *algoviz.Node, live []bool) {
	if !live[node.ID()] {
		live[node.ID()] = true
		for _, child := range node.Children() {
			reach(child, live)
		}
	}
}

// release frees the nodes of a replaced root that no kept version and no newer root can reach.
func (h *hamt) release(old *algoviz.Node) {
	live := make([]bool, len(h.kind))
	reach(h.root, live)
	for _, kept := range h.saved {
		reach(kept, live)
	}
	h.sweep(old, live)
}

func (h *hamt) sweep(node *algoviz.Node, live []bool) {
	if !live[node.ID()] {
		live[node.ID()] = true // freed: not to be visited again
		h.nodes.Free(node)
		for _, child := range node.Children() {
			h.sweep(child, live)
		}
	}
}

// get returns the value of the key in a saved version, or in the current one (version 0), and
// false if it has none.
func (h *hamt) get(name string, version int) (int, bool) {
	h.clearMarks()
	hash := shortHash(name)
	node := h.root
	if version != 0 {
		node = h.saved[version-1]
	}
	level := 0
	for h.kind[node.ID()] == branchKind {
		h.nodes.Pointer("cur", node)
		slot := slotOf(hash, level)
		bits := h.bitmap[node.ID()]
		bit := 1 << slot
		if bits&bit == 0 {
			h.mark(node, "target")
			h.t.Note("Slot " + strconv.Itoa(slot) + " of bitmap " + bitmapText(bits) +
				" is 0: no key whose hash goes this way is stored")
			h.nodes.Drop("cur")
			return 0, false
		}
		index := popcount(bits & (bit - 1))
		h.t.Note("Slot " + strconv.Itoa(slot) + " of bitmap " + bitmapText(bits) + " is 1, with " + strconv.Itoa(index) +
			" filled before it: follow child " + strconv.Itoa(index))
		node = node.ChildAt(index)
		level++
	}
	h.nodes.Pointer("cur", node)
	entries := []*algoviz.Node{node}
	if h.kind[node.ID()] != leafKind {
		entries = node.Children()
	}
	found, ok := 0, false
	for _, entry := range entries {
		if !ok && h.key[entry.ID()] == name {
			h.mark(entry, "path")
			found, ok = entry.Value(), true
		}
	}
	if !ok {
		h.mark(node, "target")
		h.t.Note("The hash leads here, but the key stored here is not \"" + name + "\"")
	}
	h.nodes.Drop("cur")
	return found, ok
}

func (h *hamt) mark(node *algoviz.Node, state string) {
	node.Mark(state)
	h.marked = append(h.marked, node)
}

func (h *hamt) clearMarks() {
	for _, node := range h.marked {
		node.Mark("idle")
	}
	h.marked = nil
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "New node")
	t.Legend("tree", "Shared with the saved version")
	t.Legend("path", "Found")
	t.Legend("target", "Miss decided here")
	trie := newHamt(t)
	for _, operation := range input.Get("operations").Items() {
		what := operation.At(0).Str()
		switch what {
		case "insert":
			name := operation.At(1).Str()
			value := operation.At(2).Int()
			t.Note("Insert \"" + name + "\" = " + strconv.Itoa(value) + ". Its hash chooses slots " + slotsText(shortHash(name)) +
				", one per level")
			trie.insert(name, value)
		case "save":
			version := trie.save()
			t.Note("Keep this version as v" + strconv.Itoa(version) +
				": from now on its nodes may be shared but never changed or freed")
		case "get":
			name := operation.At(1).Str()
			version := 0
			if operation.Len() > 2 {
				version = operation.At(2).Int()
			}
			where := "the current version"
			if version > 0 {
				where = "v" + strconv.Itoa(version)
			}
			t.Note("Look up \"" + name + "\" in " + where + ". Its hash chooses slots " + slotsText(shortHash(name)))
			if value, ok := trie.get(name, version); ok {
				t.Set("\""+name+"\" in "+where, value)
			} else {
				t.Set("\""+name+"\" in "+where, "none")
			}
		}
	}
}
