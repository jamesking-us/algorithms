// A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string.
package radixtree

import (
	"strings"

	"algoviz"
)

const alphabet = "abcdefghijklmnopqrstuvwxyz"

// commonPrefix counts how many leading letters two strings share.
func commonPrefix(a, b string) int {
	count := 0
	for count < len(a) && count < len(b) && a[count] == b[count] {
		count++
	}
	return count
}

// tree stores words: non-empty strings of lowercase letters.
//
// Every link carries one or more letters, and the links out of one node all begin with
// different letters. Apart from the root, a node exists only where a word ends or where two
// or more words part: no node is there just to pass one letter on.
type tree struct {
	t        *algoviz.Tracer
	nodes    *algoviz.Nodes
	root     *algoviz.Node
	endsWord []bool          // does a word end at this node? By node id.
	labels   [][]string      // by node id: the label of the link that starts with each letter, or ""
	marked   []*algoviz.Node // word ends still marked by the last prefix query
	inside   string          // set by walk: the label of the link that the text ended inside, or ""
	beyond   string          // set by walk: the letters of that link that lie beyond the end of the text
}

func newTree(t *algoviz.Tracer) *tree {
	tr := &tree{t: t, nodes: t.Nodes("tree", "tree")}
	tr.root = tr.create()
	return tr
}

// insert adds a word. It returns false if the word was already there.
func (tr *tree) insert(word string) bool {
	tr.clearMarks()
	tr.t.Note("Insert \"" + word + "\"")
	cur := tr.root
	tr.nodes.Pointer("cur", cur)
	done := 0
	for done < len(word) {
		tr.progress(word, done)
		rest := word[done:]
		label := tr.labelFor(cur, rest[0])
		if label == "" {
			// Nothing below starts with the next letter: the whole rest becomes one new link.
			leaf := tr.create()
			tr.link(cur, rest, leaf)
			cur = leaf
			done = len(word)
		} else {
			shared := commonPrefix(label, rest)
			child := cur.Child(label)
			if shared < len(label) {
				child = tr.split(cur, label, shared, rest)
			}
			cur = child
			done += shared
		}
		tr.nodes.Pointer("cur", cur)
	}
	tr.progress(word, done)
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
	tr.t.Note("Search for the word \"" + word + "\"")
	end := tr.walk(word)
	found := false
	if end != nil {
		if tr.inside != "" {
			tr.t.Note("\"" + word + "\" ends inside the link \"" + tr.inside + "\", where there is no node: it is not stored")
		} else if tr.endsWord[end.ID()] {
			found = true
			tr.t.Note("A word ends here: \"" + word + "\" is stored")
		} else {
			tr.t.Note("No word ends here: \"" + word + "\" is only the start of longer words")
		}
	}
	tr.nodes.Drop("cur")
	return found
}

// startsWith returns every stored word that begins with this prefix, in alphabetical order.
func (tr *tree) startsWith(prefix string) []string {
	tr.clearMarks()
	tr.t.Note("Find the words that start with \"" + prefix + "\"")
	tr.t.Set("found", "nothing")
	var found []string
	top := tr.walk(prefix)
	if top != nil {
		if tr.inside != "" {
			tr.nodes.Pointer("cur", top)
			tr.t.Note("\"" + prefix + "\" ended inside the link \"" + tr.inside +
				"\" above this node: every word at or below it starts with \"" + prefix + "\"")
		} else {
			tr.t.Note("Every word at or below this node starts with \"" + prefix + "\"")
		}
		tr.collect(top, prefix+tr.beyond, &found)
	}
	tr.nodes.Drop("cur")
	return found
}

// words returns every stored word in alphabetical order, untraced.
func (tr *tree) words() []string {
	var found []string
	tr.gather(tr.root, "", &found)
	return found
}

// split puts a node on the link label below above, after its first shared letters. It
// returns the new node.
func (tr *tree) split(above *algoviz.Node, label string, shared int, rest string) *algoviz.Node {
	head := label[:shared]
	tail := label[shared:]
	if shared == len(rest) {
		tr.t.Note("\"" + rest + "\" ends inside the link \"" + label + "\": split it into \"" + head + "\" and \"" + tail +
			"\" to make a node where the word ends")
	} else {
		tr.t.Note("The link \"" + label + "\" and \"" + rest + "\" part after \"" + head + "\": split it into \"" + head +
			"\" and \"" + tail + "\"")
	}
	below := above.Child(label)
	middle := tr.create()
	tr.link(middle, tail, below)
	above.SetChild(label, nil)
	tr.link(above, head, middle)
	return middle
}

// walk follows text down from the root.
//
// It returns the node where it ends. If it ends inside a link, it returns the node below that
// link, and leaves the link's label in inside and its unused letters in beyond. It returns nil
// if the tree parts from the text.
func (tr *tree) walk(text string) *algoviz.Node {
	tr.inside = ""
	tr.beyond = ""
	cur := tr.root
	tr.nodes.Pointer("cur", cur)
	done := 0
	for done < len(text) {
		tr.progress(text, done)
		rest := text[done:]
		label := tr.labelFor(cur, rest[0])
		if label == "" {
			tr.t.Note("No link below this node starts with \"" + rest[:1] + "\": nothing stored starts with \"" +
				text + "\"")
			return nil
		}
		shared := commonPrefix(label, rest)
		if shared < len(label) && shared < len(rest) {
			tr.t.Note("The link \"" + label + "\" and \"" + rest + "\" part after \"" + label[:shared] +
				"\": nothing stored starts with \"" + text + "\"")
			return nil
		}
		cur = cur.Child(label)
		if shared < len(label) {
			tr.inside = label
			tr.beyond = label[shared:]
			done = len(text)
		} else {
			done += shared
			tr.nodes.Pointer("cur", cur)
		}
	}
	tr.progress(text, done)
	return cur
}

// collect visits the subtree under node, whose path spells text, and adds its words to found
// in order.
func (tr *tree) collect(node *algoviz.Node, text string, found *[]string) {
	if tr.endsWord[node.ID()] {
		*found = append(*found, text)
		node.Mark("path")
		tr.marked = append(tr.marked, node)
		tr.t.Set("found", strings.Join(*found, ", "))
	}
	for i := 0; i < len(alphabet); i++ {
		label := tr.labelFor(node, alphabet[i])
		if label != "" {
			below := node.Child(label)
			tr.nodes.Pointer("cur", below)
			tr.collect(below, text+label, found)
		}
	}
}

// create makes a new node with no links.
func (tr *tree) create() *algoviz.Node {
	tr.endsWord = append(tr.endsWord, false)
	tr.labels = append(tr.labels, make([]string, len(alphabet)))
	return tr.nodes.Create(0, "·")
}

// labelFor returns the label of the link below node that starts with letter, or "" if there
// is none.
func (tr *tree) labelFor(node *algoviz.Node, letter byte) string {
	return tr.labels[node.ID()][letter-'a']
}

// link hangs below under above on a link that carries label, in place of any link with the
// same first letter.
func (tr *tree) link(above *algoviz.Node, label string, below *algoviz.Node) {
	tr.labels[above.ID()][label[0]-'a'] = label
	above.SetChild(label, below)
}

// progress shows how much of the text has been matched: a bar stands between the matched
// letters and the rest.
func (tr *tree) progress(text string, done int) {
	tr.t.Set("matched", text[:done]+"|"+text[done:])
}

// clearMarks turns the word ends that the last prefix query marked back into plain word ends.
func (tr *tree) clearMarks() {
	for _, node := range tr.marked {
		node.Mark("done")
	}
	tr.marked = tr.marked[:0]
}

func (tr *tree) gather(node *algoviz.Node, text string, found *[]string) {
	if tr.endsWord[node.ID()] {
		*found = append(*found, text)
	}
	for i := 0; i < len(alphabet); i++ {
		label := tr.labelFor(node, alphabet[i])
		if label != "" {
			tr.gather(node.Child(label), text+label, found)
		}
	}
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
		case "starts_with":
			tr.startsWith(word)
		}
	}
}
