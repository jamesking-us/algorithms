// A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters.
package ternarysearchtree

import (
	"strings"

	"algoviz"
)

const (
	less  = "<" // to letters that come before this one, in the same position of a word
	match = "=" // to the next letter of the words that have this letter here
	more  = ">" // to letters that come after this one, in the same position
)

// tree stores words: non-empty strings of lowercase letters.
//
// Each node holds one letter (its value is the letter's character code). Along the < and >
// links the letters of one position form a binary search tree; following = moves on to the
// next position. A word is stored if its walk ends at a marked node.
type tree struct {
	t        *algoviz.Tracer
	nodes    *algoviz.Nodes
	root     *algoviz.Node
	endsWord []bool          // does a word end at this node? By node id.
	marked   []*algoviz.Node // word ends the last prefix search marked as found
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{t: t, nodes: t.Nodes("tree", "tree")}
}

// insert adds a word, creating the nodes its walk is missing. It returns false if the word was
// already there.
func (tr *tree) insert(word string) bool {
	tr.clearMarks()
	tr.t.Note("Insert \"" + word + "\"")
	if tr.root == nil {
		tr.root = tr.create(word[0])
		tr.nodes.Pointer("root", tr.root)
	}
	cur := tr.root
	i := 0
	tr.t.Set("letter", word[i:i+1])
	for {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		letter := int(word[i])
		var side string
		if letter < here {
			side = less
		} else if letter > here {
			side = more
		} else if i == len(word)-1 {
			break // the last letter matches: the word ends at this node
		} else {
			side = match
			i++
			tr.t.Set("letter", word[i:i+1])
		}
		child := cur.Child(side)
		if child == nil {
			child = tr.create(word[i])
			cur.SetChild(side, child)
		}
		cur = child
	}
	added := !tr.endsWord[cur.ID()]
	if added {
		tr.endsWord[cur.ID()] = true
		cur.Mark("done")
	} else {
		tr.t.Note("\"" + word + "\" is already stored: nothing changes")
	}
	tr.nodes.Drop("cur")
	return added
}

// contains reports whether exactly this word is stored.
func (tr *tree) contains(word string) bool {
	tr.clearMarks()
	tr.t.Note("Search for \"" + word + "\"")
	end := tr.walk(word)
	found := end != nil && tr.endsWord[end.ID()]
	if found {
		tr.t.Note("A word ends here: \"" + word + "\" is stored")
	} else if end != nil {
		tr.t.Note("No word ends here: \"" + word + "\" is only the start of longer words")
	}
	if tr.root != nil {
		tr.nodes.Drop("cur")
	}
	return found
}

// withPrefix returns every stored word that starts with prefix, in alphabetical order.
func (tr *tree) withPrefix(prefix string) []string {
	tr.clearMarks()
	tr.t.Note("Find the words that start with \"" + prefix + "\"")
	var found []string
	end := tr.walk(prefix)
	if end != nil {
		tr.t.Note("Every word that starts with \"" + prefix + "\" ends at this node or below its \"=\" link")
		if tr.endsWord[end.ID()] {
			tr.addFound(end, prefix, &found)
		}
		tr.collect(end.Child(match), prefix, &found)
	}
	if len(found) == 0 {
		tr.t.Set("found", "none")
	} else {
		tr.t.Set("found", strings.Join(found, ", "))
	}
	if tr.root != nil {
		tr.nodes.Drop("cur")
	}
	return found
}

// walk follows the letters of text down from the root. It returns the node of its last
// letter, or nil.
func (tr *tree) walk(text string) *algoviz.Node {
	cur := tr.root
	i := 0
	tr.t.Set("letter", text[i:i+1])
	for cur != nil {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		letter := int(text[i])
		var side string
		if letter < here {
			side = less
		} else if letter > here {
			side = more
		} else if i == len(text)-1 {
			return cur
		} else {
			side = match
			i++
			tr.t.Set("letter", text[i:i+1])
		}
		child := cur.Child(side)
		if child == nil {
			tr.t.Note("No \"" + side + "\" link here: nothing stored starts with \"" + text[:i+1] + "\"")
		}
		cur = child
	}
	return nil
}

// collect adds every word in this subtree to found, in alphabetical order: < side, this node,
// = side, > side.
func (tr *tree) collect(node *algoviz.Node, prefix string, found *[]string) {
	if node == nil {
		return
	}
	tr.collect(node.Child(less), prefix, found)
	tr.nodes.Pointer("cur", node)
	word := prefix + string(rune(node.Peek()))
	if tr.endsWord[node.ID()] {
		tr.addFound(node, word, found)
	}
	tr.collect(node.Child(match), word, found)
	tr.collect(node.Child(more), prefix, found)
}

func (tr *tree) addFound(node *algoviz.Node, word string, found *[]string) {
	*found = append(*found, word)
	node.Mark("path")
	tr.marked = append(tr.marked, node)
}

func (tr *tree) create(letter byte) *algoviz.Node {
	tr.endsWord = append(tr.endsWord, false)
	return tr.nodes.Create(int(letter), string(letter))
}

// clearMarks: found words go back to being plain word ends.
func (tr *tree) clearMarks() {
	for _, node := range tr.marked {
		node.Mark("done")
	}
	tr.marked = tr.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t)
	for _, operation := range input.Get("operations").Items() {
		word := operation.At(1).Str()
		switch operation.At(0).Str() {
		case "insert":
			tr.insert(word)
		case "contains":
			tr.contains(word)
		case "with_prefix":
			tr.withPrefix(word)
		}
	}
}
