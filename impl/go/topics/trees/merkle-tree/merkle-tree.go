// A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them.
package merkletree

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	offset = 2166136261 // where the 32-bit FNV-1a hash starts
	prime  = 16777619   // what it multiplies by after every byte
	leaf   = 0          // the first byte hashed for a block
	inner  = 1          // the first byte hashed for a pair of hashes
	hex    = "0123456789abcdef"
)

// mix is one step of FNV-1a: fold one byte into a 32-bit state. The product stays below 2^57.
func mix(state, b int) int { return ((state ^ b) * prime) & 0xFFFFFFFF }

// fold folds a 32-bit state into the 16 bits that this tree stores and shows.
func fold(state int) int { return (state >> 16) ^ (state & 0xFFFF) }

// hashBlock is the hash of a data block: a string of ASCII characters.
func hashBlock(block string) int {
	state := mix(offset, leaf)
	for i := 0; i < len(block); i++ {
		state = mix(state, int(block[i]))
	}
	return fold(state)
}

// hashPair is the hash of two hashes, in this order.
func hashPair(left, right int) int {
	state := mix(offset, inner)
	state = mix(state, left>>8)
	state = mix(state, left&0xFF)
	state = mix(state, right>>8)
	state = mix(state, right&0xFF)
	return fold(state)
}

// hex4 writes a 16-bit hash as four hexadecimal digits.
func hex4(value int) string {
	return string([]byte{hex[(value>>12)&15], hex[(value>>8)&15], hex[(value>>4)&15], hex[value&15]})
}

// step is one step of an inclusion proof: a sibling, and whether it is on the left.
type step struct {
	sibling *algoviz.Node
	onLeft  bool
}

// tree is a hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every
// other node the hash of its two children.
//
// A node over n > 1 blocks puts the largest power of two below n on its left and the rest on
// its right. A block left over at the end of a level is therefore not paired with a copy of
// itself: it moves up unchanged until it has a partner.
type tree struct {
	t        *algoviz.Tracer
	nodes    *algoviz.Nodes
	root     *algoviz.Node
	leaves   []*algoviz.Node // the leaf of each block, by block number
	parents  []*algoviz.Node // by node id
	sizes    []int           // how many blocks lie under each node, by node id
	marked   []*algoviz.Node // nodes still marked by the last operation
	compared int             // how many pairs of nodes the last comparison of two trees looked at
}

func newTree(t *algoviz.Tracer, id string, blocks []string) *tree {
	tr := &tree{t: t, nodes: t.Nodes(id, "tree")}
	tr.root = tr.build(blocks, 0, len(blocks))
	tr.nodes.Pointer("root", tr.root)
	return tr
}

// prove returns the inclusion proof for block index: the sibling at every level from its leaf
// up to the root.
//
// Each step also says whether the sibling is on the left. The proof holds one hash for each
// level, however many blocks there are.
func (tr *tree) prove(index int) []step {
	tr.clearMarks()
	tr.t.Note("Prove that block " + strconv.Itoa(index) +
		" is in the tree: collect the sibling of every node on the way up")
	var proof []step
	shown := ""
	node := tr.leaves[index]
	tr.mark(node, "target")
	for node != tr.root {
		above := tr.parents[node.ID()]
		onLeft := above.Right() == node
		sibling := above.Right()
		if onLeft {
			sibling = above.Left()
		}
		tr.mark(sibling, "frontier")
		proof = append(proof, step{sibling, onLeft})
		if shown != "" {
			shown += ", "
		}
		if onLeft {
			shown += "left "
		} else {
			shown += "right "
		}
		shown += hex4(sibling.Peek())
		tr.t.Set("proof", shown)
		node = above
		tr.mark(node, "path")
	}
	return proof
}

// verify reports whether block with this proof leads to the root.
//
// The answer comes from the block, the proof hashes and the root hash only. index is used just
// to show the verdict on the leaf that the proof was made for.
func (tr *tree) verify(index int, block string, proof []step) bool {
	tr.t.Note("Verify \"" + block + "\": hash it, then combine with each proof hash in turn")
	current := hashBlock(block)
	tr.t.Set("hash", hex4(current))
	for _, s := range proof {
		other := s.sibling.Value()
		if s.onLeft {
			current = hashPair(other, current)
		} else {
			current = hashPair(current, other)
		}
		tr.t.Set("hash", hex4(current))
	}
	expected := tr.root.Value()
	accepted := current == expected
	if accepted {
		tr.t.Note(hex4(current) + " is the root: \"" + block + "\" is the block that was hashed into the tree")
		tr.mark(tr.leaves[index], "done")
	} else {
		tr.t.Note(hex4(current) + " is not the root " + hex4(expected) + ": \"" + block +
			"\" is not what was hashed into the tree")
		tr.mark(tr.leaves[index], "rejected")
	}
	return accepted
}

// differences returns the numbers of the blocks in which a tree over equally many blocks
// differs from this one.
func (tr *tree) differences(other *tree) []int {
	tr.clearMarks()
	tr.t.Note("Compare the two trees from the roots down: equal hashes mean equal blocks below")
	var found []int
	tr.compared = 0
	tr.compare(tr.root, other.root, 0, &found)
	return found
}

// build builds the subtree over count blocks starting at block first. It returns its top node.
func (tr *tree) build(blocks []string, first, count int) *algoviz.Node {
	if count == 1 {
		block := blocks[first]
		l := tr.create(hashBlock(block), 1)
		l.Note(block)
		tr.leaves = append(tr.leaves, l)
		return l
	}
	half := 1
	for half*2 < count {
		half *= 2
	}
	left := tr.build(blocks, first, half)
	right := tr.build(blocks, first+half, count-half)
	if count-half < half {
		tr.t.Note("The left side takes " + strconv.Itoa(half) + " of these " + strconv.Itoa(count) +
			" blocks and the right side the other " + strconv.Itoa(count-half) +
			": the shorter subtree is paired as it is, not padded with copies")
	}
	leftHash := left.Value()
	rightHash := right.Value()
	top := tr.create(hashPair(leftHash, rightHash), count)
	top.SetRight(right)
	top.SetLeft(left)
	tr.parents[left.ID()] = top
	tr.parents[right.ID()] = top
	return top
}

// compare compares two nodes in the same place in the two trees, over the blocks from first on.
func (tr *tree) compare(mine, theirs *algoviz.Node, first int, found *[]int) {
	myHash := mine.Value()
	theirHash := theirs.Value()
	tr.compared++
	tr.t.Set("compared", tr.compared)
	if myHash == theirHash {
		// Everything below is the same: there is nothing to look for here.
		tr.mark(mine, "rejected")
		theirs.Mark("rejected")
		return
	}
	left := mine.Left()
	if left == nil {
		tr.mark(mine, "target")
		theirs.Mark("target")
		*found = append(*found, first)
		tr.t.Note("Block " + strconv.Itoa(first) + " differs")
		return
	}
	tr.mark(mine, "path")
	theirs.Mark("path")
	tr.compare(left, theirs.Left(), first, found)
	tr.compare(mine.Right(), theirs.Right(), first+tr.sizes[left.ID()], found)
}

// create makes a new node that holds a hash and stands over size blocks.
func (tr *tree) create(value, size int) *algoviz.Node {
	tr.parents = append(tr.parents, nil)
	tr.sizes = append(tr.sizes, size)
	return tr.nodes.Create(value, hex4(value))
}

// mark marks a node until the next operation clears it.
func (tr *tree) mark(node *algoviz.Node, state string) {
	node.Mark(state)
	if !slices.Contains(tr.marked, node) {
		tr.marked = append(tr.marked, node)
	}
}

// clearMarks removes the marks the last operation left.
func (tr *tree) clearMarks() {
	for _, node := range tr.marked {
		node.Mark("idle")
	}
	tr.marked = tr.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	blocks := input.Get("blocks").Strs()
	tr := newTree(t, "tree", blocks)
	t.Set("root", hex4(tr.root.Peek()))
	proved := 0 // the block that the last proof was made for
	var proof []step
	for _, operation := range input.Get("operations").Items() {
		switch operation.At(0).Str() {
		case "prove":
			proved = operation.At(1).Int()
			proof = tr.prove(proved)
		case "verify":
			tr.verify(proved, operation.At(1).Str(), proof)
		}
	}
	// A second tree over as many blocks, to be compared with the first.
	copied := input.Get("copy").Strs()
	if len(copied) == len(blocks) {
		other := newTree(t, "copy", copied)
		tr.differences(other)
	}
}
