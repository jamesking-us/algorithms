// Move-to-front coding: replace each character by its place in a list of symbols, then move it to
// the front.
package movetofront

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// symbolList builds a linked list of the symbols in the given order. It returns its head.
func symbolList(alphabet string, symbols *algoviz.Nodes) *algoviz.Node {
	head := symbols.Create(int(alphabet[0]), alphabet[0:1])
	last := head
	for k := 1; k < len(alphabet); k++ {
		node := symbols.Create(int(alphabet[k]), alphabet[k:k+1])
		last.SetNext(node)
		last = node
	}
	symbols.Pointer("head", head)
	return head
}

// toFront unlinks node, which follows before, and links it in at the front. It returns the new
// head.
func toFront(symbols *algoviz.Nodes, head, before, node *algoviz.Node) *algoviz.Node {
	if before == nil {
		return head // it is the head already
	}
	before.SetNext(node.Next())
	node.SetNext(head)
	symbols.Pointer("head", node)
	return node
}

// encode writes the place of each character in the list, which changes as it goes. It returns the
// list's final head.
//
// The places are written as digits, so the list may hold at most ten symbols.
func encode(source *algoviz.Text, symbols *algoviz.Nodes, head *algoviz.Node, output *algoviz.Text) *algoviz.Node {
	for i := 0; i < source.Len(); i++ {
		ch := source.Get(i)
		var before *algoviz.Node
		node := head
		index := 0
		symbols.Pointer("cur", node)
		for node.Value() != int(ch) { // walk down the list until the character is found
			before = node
			node = node.Next()
			index++
			symbols.Pointer("cur", node)
		}
		output.Append(strconv.Itoa(index))
		head = toFront(symbols, head, before, node)
		source.Mark(i, "done")
	}
	symbols.Drop("cur")
	return head
}

// decode undoes the coding with a list that starts the same way and makes exactly the same moves.
func decode(output *algoviz.Text, symbols *algoviz.Nodes, head *algoviz.Node, decoded *algoviz.Text) string {
	for k := 0; k < output.Len(); k++ {
		index := int(output.Get(k) - '0')
		var before *algoviz.Node
		node := head
		symbols.Pointer("cur", node)
		for step := 0; step < index; step++ {
			before = node
			node = node.Next()
			symbols.Pointer("cur", node)
		}
		decoded.Append(string(rune(node.Value())))
		head = toFront(symbols, head, before, node)
	}
	symbols.Drop("cur")
	return decoded.String()
}

// release frees every node of the list.
func release(symbols *algoviz.Nodes, head *algoviz.Node) {
	symbols.Drop("head")
	node := head
	for node != nil {
		after := node.Next()
		symbols.Free(node)
		node = after
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Encoded")
	source := t.Text("input", input.Get("text").Str())
	output := t.Text("output", "")
	output.Align(source, 0)
	// A real coder starts with all 256 byte values.
	chars := []byte(source.String())
	slices.Sort(chars)
	alphabet := string(slices.Compact(chars))
	symbols := t.Nodes("symbols", "list")
	head := encode(source, symbols, symbolList(alphabet, symbols), output)
	zeros := strings.Count(output.String(), "0")
	t.Note("Zeros, each the same character as the one before: " + strconv.Itoa(zeros) + " of " + strconv.Itoa(output.Len()))
	release(symbols, head)
	t.Note("The decoder starts from the same list as the encoder did")
	decoded := t.Text("decoded", "")
	decode(output, symbols, symbolList(alphabet, symbols), decoded)
	t.Note("Making the same moves, the decoder got back " + decoded.String())
}
