// Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n).
package ukkonensuffixtree

import (
	"strconv"

	"algoviz"
)

const root = 0

// suffixTree is a compressed trie of every suffix of the text. Each link carries a piece of the
// text, kept as two positions: start, and stop for an internal node or the global end for a leaf.
//
// The active point (node, edge, length) is where the next suffix to be added ends: length
// characters down the link out of node that begins with the character at position edge. remainder
// counts the suffixes still waiting to be added.
type suffixTree struct {
	text         *algoviz.Text
	s            string
	t            *algoviz.Tracer
	tree         *algoviz.Nodes
	start        []int
	stop         []int // the last position of an internal node's link; unused for a leaf
	isLeaf       []bool
	link         []int // the suffix link of an internal node
	parent       []int
	children     []map[byte]int // by first character of the link
	drawn        []string       // the label the link from the parent is drawn with
	visual       []*algoviz.Node
	names        []string
	leaves       []int // in the order made
	end          int   // the global end: every leaf's link runs to here
	internal     int   // internal nodes made so far, named A, B, C...
	activeNode   int
	activeEdge   int
	activeLength int
	remainder    int
}

func newSuffixTree(text *algoviz.Text, t *algoviz.Tracer) *suffixTree {
	st := &suffixTree{text: text, s: text.String(), t: t, end: -1, activeNode: root}
	st.tree = t.Nodes("suffix tree", "tree")
	st.newNode(-1, -1, false, "R")
	return st
}

func (st *suffixTree) newNode(from, to int, leaf bool, name string) int {
	v := len(st.start)
	st.start = append(st.start, from)
	st.stop = append(st.stop, to)
	st.isLeaf = append(st.isLeaf, leaf)
	st.link = append(st.link, root)
	st.parent = append(st.parent, -1)
	st.children = append(st.children, map[byte]int{})
	st.drawn = append(st.drawn, "")
	st.names = append(st.names, name)
	st.visual = append(st.visual, st.tree.Create(v, name))
	return v
}

func (st *suffixTree) last(v int) int {
	if st.isLeaf[v] {
		return st.end
	}
	return st.stop[v]
}

func (st *suffixTree) edgeLength(v int) int {
	return st.last(v) - st.start[v] + 1
}

// hang makes v the child of above on the link that begins with v's first character, and draws
// that link.
func (st *suffixTree) hang(above, v int) {
	label := st.s[st.start[v] : st.last(v)+1]
	st.children[above][label[0]] = v
	st.visual[above].SetChild(label, st.visual[v])
	if st.parent[v] == above && st.drawn[v] != "" && st.drawn[v] != label {
		st.visual[above].SetChild(st.drawn[v], nil) // the old drawing of the same link
	}
	st.parent[v] = above
	st.drawn[v] = label
}

func (st *suffixTree) setLink(v, target int) {
	st.link[v] = target
	st.visual[v].Note("→" + st.names[target])
}

func (st *suffixTree) showActive() {
	edge := "-"
	if st.activeLength > 0 {
		edge = st.s[st.activeEdge : st.activeEdge+1]
	}
	st.tree.Pointer("active", st.visual[st.activeNode])
	st.t.Set("active point", "("+st.names[st.activeNode]+", "+edge+", "+strconv.Itoa(st.activeLength)+")")
}

func (st *suffixTree) showRemainder(i int) {
	st.t.Set("remainder", st.remainder)
	st.text.Range("remainder", i-st.remainder+1, i)
}

// extend is phase i: add every suffix that ends with the character at position i.
func (st *suffixTree) extend(i int) {
	st.end = i // rule 1: every leaf grows by one character, and no leaf is visited
	st.redrawLeaves()
	st.remainder++
	st.showRemainder(i)
	lastNew := -1 // the internal node made last in this phase, waiting for its suffix link
	for st.remainder > 0 {
		if st.activeLength == 0 {
			st.activeEdge = i
		}
		c := st.text.Get(st.activeEdge)
		next, found := st.children[st.activeNode][c]
		if !found {
			// Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
			st.newLeaf(st.activeNode, i)
			if lastNew >= 0 {
				st.setLink(lastNew, st.activeNode)
				lastNew = -1
			}
		} else {
			length := st.edgeLength(next)
			if st.activeLength >= length {
				// The active point lies beyond this link: walk down to the node at its end and try again.
				st.activeEdge += length
				st.activeLength -= length
				st.activeNode = next
				st.showActive()
				continue
			}
			if st.text.Equal(st.start[next]+st.activeLength, st.text, i) {
				// Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
				if lastNew >= 0 {
					st.setLink(lastNew, st.activeNode)
				}
				st.activeLength++
				st.showActive()
				plural := ""
				if st.remainder > 1 {
					plural = "es"
				}
				st.t.Note("'" + st.s[i:i+1] + "' already follows the active point: rule 3, the phase ends with " +
					strconv.Itoa(st.remainder) + " suffix" + plural + " still to add")
				break
			}
			// Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
			middle := st.split(next)
			st.newLeaf(middle, i)
			if lastNew >= 0 {
				st.setLink(lastNew, middle)
			}
			lastNew = middle
		}
		st.remainder--
		st.showRemainder(i)
		if st.activeNode == root && st.activeLength > 0 {
			st.activeLength-- // the next suffix is one character shorter: drop its first character
			st.activeEdge = i - st.remainder + 1
		} else if st.activeNode != root {
			st.activeNode = st.link[st.activeNode] // the same place for the next shorter suffix
		}
		st.showActive()
	}
}

func (st *suffixTree) newLeaf(above, i int) int {
	leaf := st.newNode(i, -1, true, strconv.Itoa(i-st.remainder+1)) // named by the suffix it ends
	st.leaves = append(st.leaves, leaf)
	st.hang(above, leaf)
	return leaf
}

// split puts a new internal node on the link to next, activeLength characters down.
func (st *suffixTree) split(next int) int {
	above := st.activeNode
	old := st.drawn[next]
	st.t.Note("Split the link \"" + old + "\" after \"" + old[:st.activeLength] + "\"")
	from := st.start[next]
	middle := st.newNode(from, from+st.activeLength-1, false, string(rune('A'+st.internal)))
	st.internal++
	st.hang(above, middle)
	st.start[next] = from + st.activeLength
	st.hang(middle, next)
	st.visual[above].SetChild(old, nil)
	return middle
}

// redrawLeaves changes only the drawing: each leaf's link ends at the global end, so in memory
// nothing changes.
func (st *suffixTree) redrawLeaves() {
	for _, leaf := range st.leaves {
		st.hang(st.parent[leaf], leaf)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Leaf")
	text := t.Text("text", input.Get("text").Str())
	st := newSuffixTree(text, t)
	st.tree.Pointer("root", st.visual[root])
	st.showActive()
	for i := 0; i < text.Len(); i++ {
		text.Pointer("i", i)
		t.Set("end", i)
		st.extend(i)
	}
	text.Pointer("i", -1)
	if st.remainder > 0 { // only when the text does not end with a unique character
		text.Range("remainder", 0, -1)
	}
	for _, leaf := range st.leaves {
		st.visual[leaf].Mark("done")
	}
	t.Note(strconv.Itoa(len(st.leaves)) + " leaves, one for each suffix, and the $ keeps every suffix from ending inside another")
}
