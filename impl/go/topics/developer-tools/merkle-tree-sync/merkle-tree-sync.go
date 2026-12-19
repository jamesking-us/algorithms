// Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
// that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
// hash of one file, and every node above is the hash of its two children. Compare the roots; where two
// hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
// down to the children, until it reaches the files that differ.
package merkletreesync

import (
	"strconv"
	"strings"

	"algoviz"
)

// fnv1a is 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
func fnv1a(text string) uint32 {
	var h uint32 = 2166136261
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= 16777619
	}
	return h
}

// fold16 folds a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
func fold16(h uint32) int {
	return int((h >> 16) ^ (h % 65536))
}

// hex4 is a 16-bit hash as four hexadecimal digits.
func hex4(h int) string {
	digits := "0123456789abcdef"
	var out strings.Builder
	for shift := 12; shift >= 0; shift -= 4 {
		out.WriteByte(digits[(h>>shift)%16])
	}
	return out.String()
}

// hashTree is a hash tree over the slots of a fixed list of file names. The shape depends only on the
// number of names, so two machines that agree on the names build trees whose nodes correspond one to
// one. Nodes are numbered in the order they are finished: children before their parent, the root last.
type hashTree struct {
	hash  []int
	left  []int // the children of each node, or -1 for a leaf
	right []int
	file  []int // the first file under each node: for a leaf, its own
	root  int
}

func newHashTree(names, contents []string) *hashTree {
	tree := &hashTree{}
	tree.root = tree.build(names, contents, 0, len(names))
	return tree
}

func (h *hashTree) size() int { return len(h.hash) }

// build builds the subtree over `count` files starting at file `first`. Return its top node.
func (h *hashTree) build(names, contents []string, first, count int) int {
	if count == 1 {
		// A leaf hashes the name with the content; a file that is absent has empty content.
		return h.add(fold16(fnv1a(names[first]+"="+contents[first])), -1, -1, first)
	}
	half := (count + 1) / 2
	l := h.build(names, contents, first, half)
	r := h.build(names, contents, first+half, count-half)
	return h.add(fold16(fnv1a(hex4(h.hash[l])+hex4(h.hash[r]))), l, r, first)
}

func (h *hashTree) add(hash, l, r, f int) int {
	h.hash = append(h.hash, hash)
	h.left = append(h.left, l)
	h.right = append(h.right, r)
	h.file = append(h.file, f)
	return len(h.hash) - 1
}

// draw draws a tree: one traced node per tree node, showing its hash, with the file name under a leaf.
func draw(tree *hashTree, names []string, nodes *algoviz.Nodes) []*algoviz.Node {
	var picture []*algoviz.Node
	for k := 0; k < tree.size(); k++ {
		node := nodes.Create(tree.hash[k], hex4(tree.hash[k]))
		if tree.left[k] < 0 {
			node.Note(names[tree.file[k]])
		} else {
			node.SetLeft(picture[tree.left[k]])
			node.SetRight(picture[tree.right[k]])
		}
		picture = append(picture, node)
	}
	return picture
}

type sync struct {
	ours      *hashTree
	theirs    *hashTree
	picture   []*algoviz.Node
	t         *algoviz.Tracer
	compared  int   // how many hashes have been asked for and compared
	differing []int // the files found to differ
}

// compare compares one node of our tree with the same node of theirs, and goes down only if they differ.
func (s *sync) compare(node int) {
	mine := s.picture[node].Value()
	yours := s.theirs.hash[node] // in a real sync this is one request to the other machine
	s.compared++
	s.t.Set("their hash", hex4(yours))
	s.t.Set("hashes compared", s.compared)
	if mine == yours {
		s.picture[node].Mark("done") // everything below is the same: skip it
	} else if s.ours.left[node] < 0 {
		s.picture[node].Mark("target")
		s.differing = append(s.differing, s.ours.file[node])
	} else {
		s.picture[node].Mark("path")
		s.compare(s.ours.left[node])
		s.compare(s.ours.right[node])
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Same hash: skip everything below")
	t.Legend("path", "Hashes differ: look below")
	t.Legend("target", "This file differs")
	names := input.Get("names").Strs()
	ourFiles := input.Get("ours").Strs()
	theirFiles := input.Get("theirs").Strs()
	ours := newHashTree(names, ourFiles)
	theirs := newHashTree(names, theirFiles)
	picture := draw(ours, names, t.Nodes("our tree", "tree"))
	s := &sync{ours: ours, theirs: theirs, picture: picture, t: t}
	s.compare(ours.root)
	files := len(names)
	if len(s.differing) == 0 {
		t.Note("The roots are equal, so all " + strconv.Itoa(files) + " files are: one comparison instead of " +
			strconv.Itoa(files))
		return
	}
	found := []string{}
	for _, file := range s.differing {
		if ourFiles[file] == "" {
			t.Note("File " + names[file] + " exists only on their side: fetch it")
		} else if theirFiles[file] == "" {
			t.Note("File " + names[file] + " exists only on our side: send it")
		}
		found = append(found, names[file])
	}
	t.Note(strconv.Itoa(s.compared) + " hashes compared to find " + strconv.Itoa(len(found)) + " of " +
		strconv.Itoa(files) + " files that differ (" + strings.Join(found, ", ") +
		"). Comparing the hash of every file takes " + strconv.Itoa(files))
}
