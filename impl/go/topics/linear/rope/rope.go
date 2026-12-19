// A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
// cutting one in two, inserting and deleting move a few links instead of copying the text.
package rope

import (
	"algoviz"
	"strconv"
)

// rope is a string as a tree. A leaf holds a piece of the text; its value is the piece's length.
//
// Every other node has two children, and its value is its weight: the number of characters
// under its left child. The tree is not rebalanced.
type rope struct {
	t     *algoviz.Tracer
	nodes *algoviz.Nodes
	text  []string // text[id] is the piece held by leaf number id
	root  *algoviz.Node
}

func newRope(t *algoviz.Tracer, pieces []string) *rope {
	r := &rope{t: t, nodes: t.Nodes("rope", "tree")}
	r.root = r.build(pieces, 0, len(pieces))
	r.nodes.Pointer("root", r.root)
	return r
}

// leaf makes a new leaf holding a piece of text.
func (r *rope) leaf(piece string) *algoviz.Node {
	node := r.nodes.Create(len(piece), piece)
	for len(r.text) <= node.ID() {
		r.text = append(r.text, "")
	}
	r.text[node.ID()] = piece
	return node
}

// build makes a balanced tree over pieces[lo, hi), or nil if there are none.
func (r *rope) build(pieces []string, lo, hi int) *algoviz.Node {
	if lo == hi {
		return nil
	}
	if hi-lo == 1 {
		return r.leaf(pieces[lo])
	}
	mid := (lo + hi) / 2
	left := r.build(pieces, lo, mid)
	right := r.build(pieces, mid, hi)
	weight := length(left)
	node := r.nodes.Create(weight)
	node.SetLeft(left)
	node.SetRight(right)
	return node
}

// length is how many characters are under a node: its own value plus those of the nodes down
// its right side.
func length(node *algoviz.Node) int {
	total := 0
	for node != nil {
		total += node.Value() // a weight counts the left subtree, so only the right one is still to add
		node = node.Right()
	}
	return total
}

// index returns the character at position i, counting from 0. The position must exist.
func (r *rope) index(i int) byte {
	node := r.root
	r.t.Set("i", i)
	r.nodes.Pointer("cur", node)
	for node.Left() != nil {
		weight := node.Value()
		if i < weight {
			node = node.Left()
		} else {
			i -= weight // skip the whole left subtree
			r.t.Set("i", i)
			node = node.Right()
		}
		r.nodes.Pointer("cur", node)
	}
	letter := r.text[node.ID()][i]
	r.nodes.Drop("cur")
	return letter
}

// concat joins a second rope, built from pieces, to the end of this one.
func (r *rope) concat(pieces []string) {
	other := r.build(pieces, 0, len(pieces))
	if other != nil {
		r.nodes.Pointer("tail", other)
		r.join(other)
		r.nodes.Drop("tail")
	}
}

// join concatenates: one new root above this rope and the tree other. No text is copied.
func (r *rope) join(other *algoviz.Node) {
	if other == nil {
		return
	}
	if r.root == nil {
		r.root = other
		r.nodes.Pointer("root", r.root)
		return
	}
	weight := length(r.root)
	node := r.nodes.Create(weight)
	r.nodes.Pointer("root", node)
	node.SetLeft(r.root)
	node.SetRight(other)
	r.root = node
}

// split cuts the rope after its first i characters. It keeps those; the rest is returned as a
// tree of its own.
func (r *rope) split(i int) *algoviz.Node {
	tail := r.cut(i)
	if tail != nil {
		r.nodes.Pointer("tail", tail)
	}
	return tail
}

// discard throws away a tree that split returned.
func (r *rope) discard(tail *algoviz.Node) {
	if tail != nil {
		r.nodes.Drop("tail")
		r.release(tail)
	}
}

// cut splits, without showing where the second tree is.
func (r *rope) cut(i int) *algoviz.Node {
	first, second := r.splitTree(r.root, i)
	if first != r.root {
		r.root = first
		r.nodes.Pointer("root", r.root)
	}
	return second
}

// splitTree cuts the tree under node after its first i characters. It returns the two trees
// the cut leaves: the part before it and the part after it. Either may be nil.
func (r *rope) splitTree(node *algoviz.Node, i int) (*algoviz.Node, *algoviz.Node) {
	if node == nil || i == 0 {
		return nil, node
	}
	if node.Left() == nil {
		piece := r.text[node.ID()]
		if i == len(piece) {
			return node, nil
		}
		// The cut falls inside this piece: two shorter leaves replace it.
		first := r.leaf(piece[:i])
		second := r.leaf(piece[i:])
		r.nodes.Free(node)
		return first, second
	}
	weight := node.Value()
	if i < weight {
		// The cut is in the left subtree: this node keeps what is after the cut.
		first, second := r.splitTree(node.Left(), i)
		if node.Left() != second {
			node.SetLeft(second)
		}
		node.SetValue(weight - i)
		return first, node
	}
	if i == weight {
		// The cut falls exactly between the two subtrees: this node is not needed any more.
		first := node.Left()
		second := node.Right()
		r.nodes.Free(node)
		return first, second
	}
	// The cut is in the right subtree: this node keeps what is before the cut.
	first, second := r.splitTree(node.Right(), i-weight)
	if second != nil && node.Right() != first {
		node.SetRight(first)
	}
	return node, second
}

// insert puts a piece of text, not empty, in before position i: one split and two
// concatenations.
func (r *rope) insert(i int, piece string) {
	tail := r.split(i)
	leaf := r.leaf(piece)
	r.join(leaf)
	if tail != nil {
		r.join(tail)
		r.nodes.Drop("tail")
	}
}

// delete removes the characters from position i up to but not including j: two splits and one
// concatenation.
func (r *rope) delete(i, j int) {
	tail := r.split(j)
	middle := r.cut(i)
	r.release(middle)
	if tail != nil {
		r.join(tail)
		r.nodes.Drop("tail")
	}
}

// release frees every node of a tree that has been cut off.
func (r *rope) release(node *algoviz.Node) {
	if node == nil {
		return
	}
	r.release(node.Left())
	r.release(node.Right())
	r.nodes.Free(node)
}

// stringUnder is the text under a node, read off its leaves from left to right. Untraced.
func (r *rope) stringUnder(node *algoviz.Node) string {
	if node == nil {
		return ""
	}
	if node.Left() == nil {
		return r.text[node.ID()]
	}
	return r.stringUnder(node.Left()) + r.stringUnder(node.Right())
}

// String is the whole text. Untraced.
func (r *rope) String() string {
	return r.stringUnder(r.root)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	r := newRope(t, input.Get("pieces").Strs())
	t.Set("text", r.String())
	var cutOff *algoviz.Node // what the last split cut off: shown until the next operation
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		r.discard(cutOff)
		cutOff = nil
		switch name {
		case "index":
			i := operation.At(1).Int()
			letter := r.index(i)
			t.Note("Character " + strconv.Itoa(i) + " is \"" + string(letter) + "\"")
		case "concat":
			r.concat(operation.At(1).Strs())
			t.Set("text", r.String())
		case "split":
			i := operation.At(1).Int()
			cutOff = r.split(i)
			t.Set("text", r.String())
			t.Note("Split after " + strconv.Itoa(i) + " characters: \"" + r.String() + "\" and \"" + r.stringUnder(cutOff) + "\"")
		case "insert":
			i := operation.At(1).Int()
			piece := operation.At(2).Str()
			t.Note("Insert \"" + piece + "\" before character " + strconv.Itoa(i) + ": split there, then join on the piece and the rest")
			r.insert(i, piece)
			t.Set("text", r.String())
		case "delete":
			i := operation.At(1).Int()
			j := operation.At(2).Int()
			t.Note("Delete characters " + strconv.Itoa(i) + " up to " + strconv.Itoa(j) + ": split at both ends, then join the outer parts")
			r.delete(i, j)
			t.Set("text", r.String())
		}
	}
}
