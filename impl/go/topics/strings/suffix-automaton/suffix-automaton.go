// Suffix automaton: the smallest automaton that accepts every substring of a text, built one
// character at a time.
package suffixautomaton

import (
	"slices"
	"strconv"

	"algoviz"
)

const colLen, colLink = 0, 1 // the columns of the table of states

// automaton is states joined by transitions, each labelled with a character.
//
// A state stands for a set of substrings that end at the same places in the text. len is the
// length of the longest of them, and the suffix link leads to the state of the longest suffix that
// ends at more places. Reading a substring from state 0 along the transitions always ends in a
// state; reading anything else falls off.
type automaton struct {
	t        *algoviz.Tracer
	alphabet []byte
	table    *algoviz.Grid
	graph    *algoviz.Nodes
	nodes    []*algoviz.Node // node s is state s
	last     int
}

func newAutomaton(text *algoviz.Text, t *algoviz.Tracer) *automaton {
	a := &automaton{t: t}
	letters := []byte(text.String())
	slices.Sort(letters)
	a.alphabet = slices.Compact(letters)
	rows := max(text.Len()+1, 2*text.Len()-1) // the most states a text of n characters can need
	var labels []string
	for s := 0; s < rows; s++ {
		labels = append(labels, strconv.Itoa(s))
	}
	a.table = t.Table("states", labels, []string{"len", "link"})
	a.graph = t.Nodes("automaton", "tree")
	a.last = a.newState(0) // state 0 stands for the empty string
	a.table.Set(0, colLink, -1)
	return a
}

func (a *automaton) newState(length int) int {
	node := a.graph.Create(len(a.nodes))
	a.nodes = append(a.nodes, node)
	a.table.Set(node.ID(), colLen, length)
	return node.ID()
}

// follow returns the suffix link of state p, shown by moving the pointer name there (-1 from
// state 0).
func (a *automaton) follow(p int, name string) int {
	p = a.table.Get(p, colLink)
	if p >= 0 {
		a.graph.Pointer(name, a.nodes[p])
	}
	return p
}

// extend adds one character to the end of the text read so far.
func (a *automaton) extend(ch byte) {
	letter := string(ch)
	lastLen := a.table.Get(a.last, colLen)
	cur := a.newState(lastLen + 1)
	a.graph.Pointer("cur", a.nodes[cur])
	// Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
	p := a.last
	a.graph.Pointer("p", a.nodes[p])
	for p >= 0 && a.nodes[p].Child(letter) == nil {
		a.nodes[p].SetChild(letter, a.nodes[cur])
		p = a.follow(p, "p")
	}
	if p < 0 {
		a.table.Set(cur, colLink, 0) // no shorter suffix occurred before: link to the empty string
	} else {
		q := a.nodes[p].Child(letter).ID()
		a.graph.Pointer("q", a.nodes[q])
		pLen := a.table.Get(p, colLen)
		qLen := a.table.Get(q, colLen)
		if pLen+1 == qLen {
			a.table.Set(cur, colLink, q) // q's longest string is exactly the suffix: link to it
		} else {
			// q also holds longer strings that do not end here: split off a clone for the shorter ones.
			clone := a.newState(pLen + 1)
			a.graph.Pointer("clone", a.nodes[clone])
			qLink := a.table.Get(q, colLink)
			a.table.Set(clone, colLink, qLink)
			for _, c := range a.alphabet {
				target := a.nodes[q].Child(string(c))
				if target != nil {
					a.nodes[clone].SetChild(string(c), target)
				}
			}
			for p >= 0 && a.nodes[p].Child(letter) == a.nodes[q] {
				a.nodes[p].SetChild(letter, a.nodes[clone])
				p = a.follow(p, "p")
			}
			a.table.Set(q, colLink, clone)
			a.table.Set(cur, colLink, clone)
			a.graph.Drop("clone")
		}
		a.graph.Drop("q")
	}
	a.graph.Drop("p")
	a.last = cur
	a.graph.Pointer("last", a.nodes[cur])
}

// markSuffixes marks the states of the text's suffixes: last, and everything along its suffix
// links.
func (a *automaton) markSuffixes() {
	p := a.last
	for p > 0 {
		a.nodes[p].Mark("done")
		p = a.table.Get(p, colLink)
	}
}

// countDistinct: each state s stands for len[s] - len[link[s]] different substrings, and no two
// states share one.
func (a *automaton) countDistinct() int {
	total := 0
	for s := 1; s < len(a.nodes); s++ {
		longest := a.table.Get(s, colLen)
		link := a.table.Get(s, colLink)
		shortest := a.table.Get(link, colLen) + 1
		total += longest - shortest + 1
		a.t.Set("distinct substrings", total)
	}
	return total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	a := newAutomaton(text, t)
	for i := 0; i < text.Len(); i++ {
		text.Pointer("i", i)
		a.extend(text.Get(i))
		text.Range("read", 0, i)
	}
	text.Pointer("i", -1)
	a.graph.Drop("cur")
	t.Note("Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in")
	a.markSuffixes()
	a.countDistinct()
}
