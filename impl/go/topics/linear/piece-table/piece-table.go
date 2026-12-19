// Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
// text is never changed and typed text is only ever appended to the add buffer, so an edit changes
// the list of pieces and never moves the text.
package piecetable

import (
	"algoviz"
	"strconv"
	"strings"
)

const (
	original = 0
	add      = 1
)

// pieceTable is the document as the pieces read in order. A piece says which buffer, where in
// it, and how long.
//
// Each piece is a node in a linked list; its value is its length, and it shows the text it
// stands for.
type pieceTable struct {
	buffers  [2]*algoviz.Text
	list     *algoviz.Nodes
	bufferOf []int // bufferOf[node id]: which buffer the piece is a span of
	startOf  []int // startOf[node id]: where in that buffer it starts
	head     *algoviz.Node
	shown    int // the buffer in which a piece's span is highlighted, or -1
}

func newPieceTable(t *algoviz.Tracer, text string) *pieceTable {
	p := &pieceTable{shown: -1}
	originalText := t.Text("original", text)
	added := t.Text("add buffer", "")
	p.buffers = [2]*algoviz.Text{originalText, added}
	p.list = t.Nodes("pieces", "list")
	if text != "" {
		p.head = p.piece(original, 0, len(text))
	}
	p.list.Pointer("head", p.head)
	return p
}

// piece makes a new piece: length characters of a buffer from start.
func (p *pieceTable) piece(buffer, start, length int) *algoviz.Node {
	node := p.list.Create(length) // drawn as its length: a span of text does not fit a node
	p.bufferOf = append(p.bufferOf, buffer)
	p.startOf = append(p.startOf, start)
	if buffer == original {
		node.Note("orig " + strconv.Itoa(start))
	} else {
		node.Note("add " + strconv.Itoa(start))
	}
	return node
}

// showSpan highlights in its buffer the span a piece stands for, or no span if node is nil.
func (p *pieceTable) showSpan(node *algoviz.Node) {
	buffer := -1
	if node != nil {
		buffer = p.bufferOf[node.ID()]
	}
	if p.shown != -1 && p.shown != buffer {
		p.buffers[p.shown].Range("piece", 0, -1)
	}
	if node != nil {
		start := p.startOf[node.ID()]
		p.buffers[buffer].Range("piece", start, start+node.Peek()-1)
	}
	p.shown = buffer
}

// splitAt makes a piece boundary at position and returns the pieces either side of it; either
// may be nil.
//
// Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
// piece by two: the characters before the position and those from it on.
func (p *pieceTable) splitAt(position int) (*algoviz.Node, *algoviz.Node) {
	var before *algoviz.Node
	node := p.head
	for node != nil {
		p.list.Pointer("cur", node)
		p.showSpan(node)
		length := node.Value()
		if position < length {
			break
		}
		position -= length // the whole piece comes before the position
		before = node
		node = node.Next()
	}
	p.list.Drop("cur")
	p.showSpan(nil)
	if node == nil || position == 0 {
		return before, node
	}
	// The position is inside this piece: split it in two.
	buffer := p.bufferOf[node.ID()]
	start := p.startOf[node.ID()]
	left := p.piece(buffer, start, position)
	right := p.piece(buffer, start+position, node.Peek()-position)
	left.SetNext(right)
	right.SetNext(node.Next())
	p.link(before, left)
	p.list.Free(node)
	return left, right
}

// link makes node follow before, or be the first piece if before is nil.
func (p *pieceTable) link(before, node *algoviz.Node) {
	if before == nil {
		p.head = node
		p.list.Pointer("head", node)
	} else {
		before.SetNext(node)
	}
}

// insert inserts text before character position: it appends it to the add buffer and links in
// one new piece.
func (p *pieceTable) insert(position int, text string) {
	before, after := p.splitAt(position)
	start := p.buffers[add].Len()
	p.buffers[add].Append(text)
	node := p.piece(add, start, len(text))
	node.SetNext(after)
	p.link(before, node)
}

// delete deletes count characters from position: it cuts at both ends and unlinks the pieces
// between.
func (p *pieceTable) delete(position, count int) {
	_, last := p.splitAt(position + count)
	before, after := p.splitAt(position)
	p.link(before, last)
	node := after
	for node != last {
		following := node.Next()
		p.list.Free(node)
		node = following
	}
}

// String is the document, untraced: the pieces' text in order.
func (p *pieceTable) String() string {
	var text strings.Builder
	for node := p.head; node != nil; node = node.Next() {
		start := p.startOf[node.ID()]
		text.WriteString(p.buffers[p.bufferOf[node.ID()]].String()[start : start+node.Peek()])
	}
	return text.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	table := newPieceTable(t, input.Get("text").Str())
	t.Set("document", table.String())
	for _, operation := range input.Get("operations").Items() {
		position := operation.At(1).Int()
		if operation.At(0).Str() == "insert" {
			text := operation.At(2).Str()
			t.Note("Insert \"" + text + "\" before character " + strconv.Itoa(position))
			table.insert(position, text)
		} else {
			count := operation.At(2).Int()
			t.Note("Delete " + strconv.Itoa(count) + " characters from character " + strconv.Itoa(position))
			table.delete(position, count)
		}
		t.Set("document", table.String())
	}
}
