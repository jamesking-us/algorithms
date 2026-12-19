// Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left.
package huffmancoding

import (
	"strconv"

	"algoviz"
)

// buildTree joins the trees of a forest, two at a time, into one Huffman tree and returns its root.
// Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
func buildTree(symbols string, frequencies []int, forest *algoviz.Nodes, t *algoviz.Tracer) *algoviz.Node {
	var made []*algoviz.Node // every node by its number, which is the order of creation
	// Node numbers, lightest tree first; ties go to the older node.
	pending := t.PriorityQueue("pending")
	for k := 0; k < len(symbols); k++ {
		leaf := forest.Create(frequencies[k], symbols[k:k+1])
		leaf.Note(strconv.Itoa(frequencies[k]))
		made = append(made, leaf)
		pending.Push(leaf.ID(), float64(frequencies[k]))
	}

	for pending.Len() > 1 {
		first := made[pending.Pop()]
		lighter := first.Value()
		second := made[pending.Pop()]
		heavier := second.Value()
		parent := forest.Create(lighter + heavier) // the two lightest trees become one
		parent.SetLeft(first)
		parent.SetRight(second)
		made = append(made, parent)
		pending.Push(parent.ID(), float64(lighter+heavier))
	}
	root := made[pending.Pop()]
	forest.Pointer("root", root)
	return root
}

// assignCodes reads the codes off the tree: a step to the left is a 0, a step to the right is a 1.
func assignCodes(node *algoviz.Node, code string, codes map[byte]string, symbols string) {
	if node.Left() == nil { // a leaf: the path that led here is its symbol's code
		if code == "" {
			code = "0" // a lone symbol still needs one bit
		}
		codes[symbols[node.ID()]] = code
		node.Note(code)
		node.Mark("done")
		return
	}
	assignCodes(node.Left(), code+"0", codes, symbols)
	assignCodes(node.Right(), code+"1", codes, symbols)
}

// huffman returns the code of every symbol and the message written in those codes.
// The message may use only the given symbols.
func huffman(symbols string, frequencies []int, message string, t *algoviz.Tracer) (map[byte]string, string) {
	forest := t.Nodes("tree", "tree")
	root := buildTree(symbols, frequencies, forest, t)
	codes := map[byte]string{}
	assignCodes(root, "", codes, symbols)

	total := 0 // the bits needed for a text in which every symbol appears as often as its frequency says
	fixed := 0 // the same text with a code of equal length for every symbol
	width := 1
	for (1 << width) < len(symbols) {
		width++
	}
	for k := 0; k < len(symbols); k++ {
		total += frequencies[k] * len(codes[symbols[k]])
		fixed += frequencies[k] * width
	}
	t.Set("bits", total)
	t.Set("fixed-length bits", fixed)

	text := t.Text("text", message)
	code := t.Text("code", "")
	for i := 0; i < text.Len(); i++ {
		symbol := text.Get(i)
		code.Append(codes[symbol])
	}
	return codes, code.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	huffman(input.Get("symbols").Str(), input.Get("frequencies").Ints(), input.Get("message").Str(), t)
}
