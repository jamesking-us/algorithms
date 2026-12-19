// LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases.
package lzwcompression

import (
	"slices"
	"strconv"

	"algoviz"
)

// dictionary is the phrases with their codes, kept as a trie: the path from the root to a node
// spells its phrase.
//
// The node of a phrase is labelled with the phrase and shows its code beside it. A phrase one
// character longer is a child of it, reached through a link named by that character.
type dictionary struct {
	nodes   *algoviz.Nodes
	root    *algoviz.Node
	phrases []string // by code
	byCode  []*algoviz.Node
}

func newDictionary(alphabet string, t *algoviz.Tracer) *dictionary {
	d := &dictionary{}
	d.nodes = t.Nodes("dictionary", "tree")
	d.root = d.nodes.Create(-1, "·")
	for k := 0; k < len(alphabet); k++ {
		d.add(d.root, alphabet[k])
	}
	return d
}

// add gives the phrase of parent followed by ch the next free code.
func (d *dictionary) add(parent *algoviz.Node, ch byte) *algoviz.Node {
	code := d.size()
	phrase := string(ch)
	if parent != d.root {
		phrase = d.phrases[parent.Peek()] + phrase
	}
	node := d.nodes.Create(code, phrase)
	node.Note(strconv.Itoa(code))
	parent.SetChild(string(ch), node)
	d.phrases = append(d.phrases, phrase)
	d.byCode = append(d.byCode, node)
	return node
}

func (d *dictionary) size() int {
	return len(d.phrases)
}

// compress reads the longest phrase already in the dictionary, sends its code, and adds that
// phrase plus the next character.
func compress(source *algoviz.Text, dict *dictionary, output *algoviz.List[int]) []int {
	nodes := dict.nodes
	n := source.Len()
	start := 0 // where the current phrase begins
	first := source.Get(0)
	node := dict.root.Child(string(first))
	nodes.Pointer("phrase", node)
	source.Range("phrase", 0, 0)
	for i := 1; i < n; i++ {
		ch := source.Get(i)
		longer := node.Child(string(ch))
		if longer != nil {
			node = longer // the phrase so far, one character longer, is known: keep going
			nodes.Pointer("phrase", node)
			source.Range("phrase", start, i)
			continue
		}
		output.Append(node.Value()) // the longest known phrase ends before i: send its code
		source.Range("sent", 0, i-1)
		dict.add(node, ch)
		start = i
		node = dict.root.Child(string(ch))
		nodes.Pointer("phrase", node)
		source.Range("phrase", i, i)
	}
	output.Append(node.Value())
	source.Range("sent", 0, n-1)
	source.Range("phrase", 0, -1)
	nodes.Drop("phrase")
	return output.Values()
}

// decompress rebuilds the text and, one step behind the encoder, the same dictionary.
//
// The decoder starts knowing only the single characters, marked as learned. Each code teaches it
// one more phrase: the phrase before followed by the first character of this one.
func decompress(codes *algoviz.List[int], dict *dictionary, alphabetSize int, decoded *algoviz.Text, t *algoviz.Tracer) string {
	nodes := dict.nodes
	for code := 0; code < alphabetSize; code++ {
		dict.byCode[code].Mark("visited")
	}
	known := alphabetSize
	previous := ""
	for k := 0; k < codes.Len(); k++ {
		code := codes.Get(k)
		t.Set("code", code)
		var phrase string
		if code < known {
			phrase = dict.phrases[code]
		} else {
			// The encoder added this code just before sending it: the phrase before, plus its own first character.
			t.Note("Code " + strconv.Itoa(code) + " is not known yet: it can only be " + previous +
				" plus its own first character, " + previous[0:1])
			phrase = previous + previous[0:1]
		}
		nodes.Pointer("code", dict.byCode[code])
		decoded.Append(phrase)
		if previous != "" {
			dict.byCode[known].Mark("visited") // learned: the phrase before plus the first character of this one
			known++
		}
		previous = phrase
	}
	nodes.Drop("code")
	t.Set("code", nil)
	t.Note("The decoder rebuilt the text and learned the same " + strconv.Itoa(dict.size()) + " phrases")
	return decoded.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := input.Get("text").Str()
	// A real coder starts with all 256 byte values.
	chars := []byte(text)
	slices.Sort(chars)
	alphabet := string(slices.Compact(chars))
	t.Legend("visited", "Learned")
	source := t.Text("input", text)
	dict := newDictionary(alphabet, t)
	output := t.List("output")
	codes := compress(source, dict, output)
	t.Note(strconv.Itoa(len(text)) + " characters became " + strconv.Itoa(len(codes)) + " codes")
	decoded := t.Text("decoded", "")
	decompress(output, dict, len(alphabet), decoded, t)
}
