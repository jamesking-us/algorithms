// Aho-Corasick: find every occurrence of several patterns in one pass over a text.
package ahocorasick

import (
	"strconv"
	"strings"

	"algoviz"
)

const alphabet = "abcdefghijklmnopqrstuvwxyz"

// match is one occurrence: where it starts and which pattern it is.
type match struct {
	start, pattern int
}

// automaton is a trie of the patterns with a failure link at every node.
//
// The patterns are distinct, non-empty strings of lowercase letters. A node stands for the string
// spelled on the way down to it, and its failure link leads to the node for the longest proper
// suffix of that string that is also in the trie.
type automaton struct {
	t        *algoviz.Tracer
	patterns []string
	nodes    *algoviz.Nodes
	root     *algoviz.Node
	// Four facts about every node, by node id.
	spelled []string        // the letters from the root to the node
	ends    []int           // the pattern that ends at the node, or -1
	fail    []*algoviz.Node // where to carry on when no child fits
	output  []*algoviz.Node // the nearest node along the failure links where a pattern ends
}

func newAutomaton(patterns []string, t *algoviz.Tracer) *automaton {
	a := &automaton{t: t, patterns: patterns}
	a.nodes = t.Nodes("trie", "tree")
	a.root = a.create("·", "")
	for index := 0; index < len(patterns); index++ {
		a.insert(index, patterns[index])
	}
	a.link()
	return a
}

func (a *automaton) create(label, spelledSoFar string) *algoviz.Node {
	node := a.nodes.Create(0, label)
	a.spelled = append(a.spelled, spelledSoFar)
	a.ends = append(a.ends, -1)
	a.fail = append(a.fail, nil)
	a.output = append(a.output, nil)
	return node
}

// insert adds one pattern to the trie, as in any trie.
func (a *automaton) insert(index int, pattern string) {
	a.t.Note("Insert \"" + pattern + "\"")
	cur := a.root
	a.nodes.Pointer("cur", cur)
	for k := 0; k < len(pattern); k++ {
		letter := pattern[k : k+1]
		child := cur.Child(letter)
		if child == nil {
			child = a.create(letter, a.spelled[cur.ID()]+letter)
			cur.SetChild(letter, child)
		}
		cur = child
		a.nodes.Pointer("cur", cur)
	}
	a.ends[cur.ID()] = index
	cur.Mark("done")
}

// link gives every node its failure link, level by level, so that shorter strings come first.
func (a *automaton) link() {
	a.t.Note("Failure links, level by level. A node with no note falls back to the root")
	queue := []*algoviz.Node{a.root}
	for head := 0; head < len(queue); head++ {
		node := queue[head]
		for k := 0; k < len(alphabet); k++ {
			letter := alphabet[k : k+1]
			child := node.Child(letter)
			if child == nil {
				continue
			}
			a.nodes.Pointer("cur", child)
			var target *algoviz.Node
			if node == a.root {
				target = a.root // one letter has no proper suffix but the empty string
				a.nodes.Pointer("fall", target)
			} else {
				// The child's string is the parent's plus a letter, so its suffixes are the
				// parent's suffixes plus that letter: start from the parent's failure link.
				a.nodes.Pointer("fall", a.fail[node.ID()])
				target = a.step(a.fail[node.ID()], letter, "fall")
			}
			a.fail[child.ID()] = target
			if target != a.root {
				child.Note("→" + a.spelled[target.ID()])
			}
			if a.ends[target.ID()] >= 0 {
				a.output[child.ID()] = target
			} else {
				a.output[child.ID()] = a.output[target.ID()]
			}
			queue = append(queue, child)
		}
	}
	a.nodes.Drop("fall")
	a.nodes.Drop("cur")
}

// step returns the node for the longest suffix of node's string plus the letter that is in the
// trie.
//
// It follows the child for the letter if there is one; otherwise it falls back along failure links
// until there is one, or until the root. The pointer named by the tag shows the walk.
func (a *automaton) step(node *algoviz.Node, letter, tag string) *algoviz.Node {
	for node != a.root && node.Child(letter) == nil {
		node = a.fail[node.ID()]
		a.nodes.Pointer(tag, node)
	}
	child := node.Child(letter)
	if child != nil {
		node = child
		a.nodes.Pointer(tag, node)
	}
	return node
}

// findAll returns every occurrence in the text, in the order found.
func (a *automaton) findAll(text *algoviz.Text) []match {
	var found []match
	var shown []string
	cur := a.root
	a.nodes.Pointer("cur", cur)
	for i := 0; i < text.Len(); i++ {
		text.Pointer("i", i)
		letter := string(text.Get(i))
		cur = a.step(cur, letter, "cur")
		// Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
		hit := a.output[cur.ID()]
		if a.ends[cur.ID()] >= 0 {
			hit = cur
		}
		for hit != nil {
			pattern := a.patterns[a.ends[hit.ID()]]
			start := i - len(pattern) + 1
			found = append(found, match{start, a.ends[hit.ID()]})
			shown = append(shown, pattern+" at "+strconv.Itoa(start))
			a.nodes.Pointer("hit", hit)
			text.Range("match", start, i)
			a.t.Set("matches", strings.Join(shown, ", "))
			hit = a.output[hit.ID()]
		}
		if a.ends[cur.ID()] >= 0 || a.output[cur.ID()] != nil {
			a.nodes.Drop("hit")
		}
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	patterns := input.Get("patterns").Strs()
	a := newAutomaton(patterns, t)
	found := a.findAll(text)
	if len(found) == 0 {
		t.Note("None of the patterns occurs in the text")
	}
}
