// LZ78 compression: send each new phrase as the number of the longest phrase already known and one
// more character.
package lz78compression

import (
	"strconv"

	"algoviz"
)

const rowIndex, rowChar = 0, 1 // the rows of the output table: one column for each pair sent
const none = "-"               // the character of a last pair that has none: the input ended inside a known phrase

// pair is one pair sent: the number of a known phrase and the character after it ("" for none).
type pair struct {
	index int
	ch    string
}

// dictionary is the phrases with their numbers, kept as a trie: the path from the root to a node
// spells its phrase.
//
// Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child, reached
// through a link named by that character.
type dictionary struct {
	nodes   *algoviz.Nodes
	root    *algoviz.Node
	phrases []string // by number
	byIndex []*algoviz.Node
}

func newDictionary(t *algoviz.Tracer) *dictionary {
	d := &dictionary{}
	d.nodes = t.Nodes("dictionary", "tree")
	d.root = d.nodes.Create(0, "·")
	d.root.Note("0")
	d.phrases = append(d.phrases, "")
	d.byIndex = append(d.byIndex, d.root)
	return d
}

// add gives the phrase of parent followed by ch the next number.
func (d *dictionary) add(parent *algoviz.Node, ch byte) *algoviz.Node {
	index := len(d.phrases)
	phrase := d.phrases[parent.Peek()] + string(ch)
	node := d.nodes.Create(index, phrase)
	node.Note(strconv.Itoa(index))
	parent.SetChild(string(ch), node)
	d.phrases = append(d.phrases, phrase)
	d.byIndex = append(d.byIndex, node)
	return node
}

// compress reads the longest known phrase plus one character, sends that as a pair, and adds it to
// the dictionary.
func compress(source *algoviz.Text, dict *dictionary, output *algoviz.Grid) []pair {
	nodes := dict.nodes
	var pairs []pair
	n := source.Len()
	start := 0 // where the current phrase begins
	node := dict.root
	nodes.Pointer("phrase", node)
	for i := 0; i < n; i++ {
		ch := source.Get(i)
		longer := node.Child(string(ch))
		if longer != nil {
			node = longer // the phrase so far, one character longer, is known: keep going
			nodes.Pointer("phrase", node)
			source.Range("phrase", start, i)
			continue
		}
		// The longest known phrase followed by ch is new: send it as a pair and learn it.
		index := node.Value()
		output.Set(rowIndex, len(pairs), index)
		output.SetText(rowChar, len(pairs), string(ch))
		pairs = append(pairs, pair{index, string(ch)})
		dict.add(node, ch)
		source.Range("encoded part", 0, i)
		if i > start {
			source.Range("phrase", 0, -1)
		}
		start = i + 1
		node = dict.root
		nodes.Pointer("phrase", node)
	}
	if node != dict.root {
		// The input ended inside a phrase that is already known: send its number with no character.
		index := node.Value()
		output.Set(rowIndex, len(pairs), index)
		output.SetText(rowChar, len(pairs), none)
		pairs = append(pairs, pair{index, ""})
		source.Range("encoded part", 0, n-1)
		source.Range("phrase", 0, -1)
	}
	nodes.Drop("phrase")
	return pairs
}

// decompress rebuilds the text from the pairs alone. Pair k teaches the decoder phrase k: phrase
// index plus the character.
func decompress(output *algoviz.Grid, pairs []pair, dict *dictionary, decoded *algoviz.Text, t *algoviz.Tracer) string {
	nodes := dict.nodes
	dict.root.Mark("visited")
	for k := 0; k < len(pairs); k++ {
		index := output.Get(rowIndex, k)
		output.Get(rowChar, k)
		ch := pairs[k].ch // the table shows the character; the pairs keep it
		nodes.Pointer("pair", dict.byIndex[index])
		decoded.Append(dict.phrases[index] + ch)
		if ch != "" {
			dict.byIndex[k+1].Mark("visited") // learned: phrase index followed by ch
		}
	}
	nodes.Drop("pair")
	t.Note("The decoder rebuilt the text and learned the same " + strconv.Itoa(len(dict.phrases)-1) + " phrases")
	return decoded.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := input.Get("text").Str()
	t.Legend("visited", "Learned")
	source := t.Text("input", text)
	dict := newDictionary(t)
	// At most one pair per character, so the output has room for as many pairs as the input has characters.
	var columns []string
	for k := 0; k < len(text); k++ {
		columns = append(columns, strconv.Itoa(k+1))
	}
	output := t.Table("output", []string{"index", "char"}, columns)
	pairs := compress(source, dict, output)
	t.Note(strconv.Itoa(len(text)) + " characters became " + strconv.Itoa(len(pairs)) + " pairs")
	decoded := t.Text("decoded", "")
	decompress(output, pairs, dict, decoded, t)
}
