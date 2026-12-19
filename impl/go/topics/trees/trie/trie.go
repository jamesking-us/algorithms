// A trie: a tree of letters in which the path from the root to a node spells a prefix.
package trie

import "algoviz"

const alphabet = "abcdefghijklmnopqrstuvwxyz"

// trie stores words: non-empty strings of lowercase letters.
type trie struct {
	t        *algoviz.Tracer
	nodes    *algoviz.Nodes
	root     *algoviz.Node
	endsWord []bool // does a word end at this node? By node id.
}

func newTrie(t *algoviz.Tracer) *trie {
	tr := &trie{t: t, nodes: t.Nodes("trie", "tree")}
	tr.root = tr.nodes.Create(0, "·")
	tr.endsWord = append(tr.endsWord, false)
	return tr
}

// insert adds a word. It returns false if the word was already there.
func (tr *trie) insert(word string) bool {
	tr.t.Note("Insert \"" + word + "\"")
	cur := tr.root
	tr.nodes.Pointer("cur", cur)
	for i := 0; i < len(word); i++ {
		letter := word[i : i+1]
		child := cur.Child(letter)
		if child == nil {
			child = tr.nodes.Create(0, letter)
			tr.endsWord = append(tr.endsWord, false)
			cur.SetChild(letter, child)
		}
		cur = child
		tr.nodes.Pointer("cur", cur)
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
func (tr *trie) contains(word string) bool {
	tr.t.Note("Search for the word \"" + word + "\"")
	end := tr.walk(word)
	found := end != nil && tr.endsWord[end.ID()]
	if found {
		tr.t.Note("A word ends here: \"" + word + "\" is stored")
	} else if end != nil {
		tr.t.Note("No word ends here: \"" + word + "\" is only the start of longer words")
	}
	tr.nodes.Drop("cur")
	return found
}

// startsWith reports whether any stored word begins with this prefix.
func (tr *trie) startsWith(prefix string) bool {
	tr.t.Note("Search for the prefix \"" + prefix + "\"")
	end := tr.walk(prefix)
	if end != nil {
		tr.t.Note("Every letter was matched: at least one word starts with \"" + prefix + "\"")
	}
	tr.nodes.Drop("cur")
	return end != nil
}

// words returns every stored word in alphabetical order, untraced.
func (tr *trie) words() []string {
	var found []string
	tr.collect(tr.root, "", &found)
	return found
}

// walk follows the letters of text down from the root. It returns the node reached, or nil.
func (tr *trie) walk(text string) *algoviz.Node {
	cur := tr.root
	tr.nodes.Pointer("cur", cur)
	for i := 0; i < len(text); i++ {
		letter := text[i : i+1]
		child := cur.Child(letter)
		if child == nil {
			tr.t.Note("No \"" + letter + "\" below this node: nothing stored starts with \"" + text + "\"")
			return nil
		}
		cur = child
		tr.nodes.Pointer("cur", cur)
	}
	return cur
}

func (tr *trie) collect(node *algoviz.Node, prefix string, found *[]string) {
	if tr.endsWord[node.ID()] {
		*found = append(*found, prefix)
	}
	for i := 0; i < len(alphabet); i++ {
		letter := alphabet[i : i+1]
		child := node.Child(letter)
		if child != nil {
			tr.collect(child, prefix+letter, found)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTrie(t)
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
