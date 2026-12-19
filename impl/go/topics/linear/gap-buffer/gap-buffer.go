// Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
// fills the gap, deleting widens it, and moving the cursor carries characters across it.
package gapbuffer

import (
	"algoviz"
	"strconv"
	"strings"
)

// gapBuffer keeps the characters before the cursor in slots[0..gapStart-1] and those after it in
// slots[gapEnd..].
//
// The slots between are the gap, free for typing. Each slot holds one character, stored as its
// character code and shown as the character.
type gapBuffer struct {
	t        *algoviz.Tracer
	slots    *algoviz.Buckets
	gapStart int // the cursor: the first free slot
	gapEnd   int // one past the last free slot
}

func newGapBuffer(t *algoviz.Tracer, capacity int, text string) *gapBuffer {
	b := &gapBuffer{t: t, slots: t.Buckets("buffer", capacity), gapStart: len(text), gapEnd: capacity}
	for i := 0; i < len(text); i++ {
		b.slots.PutLabelled(i, int(text[i]), text[i:i+1])
	}
	for i := b.gapStart; i < b.gapEnd; i++ {
		b.slots.Mark(i, "frontier")
	}
	b.show()
	return b
}

// insert types one character at the cursor: it fills the first slot of the gap.
func (b *gapBuffer) insert(ch byte) {
	if b.gapStart == b.gapEnd {
		b.grow()
	}
	b.slots.PutLabelled(b.gapStart, int(ch), string(rune(ch)))
	b.slots.Mark(b.gapStart, "idle")
	b.gapStart++
}

// backspace deletes the character before the cursor: its slot joins the gap. Nothing is moved.
func (b *gapBuffer) backspace() {
	if b.gapStart == 0 {
		return
	}
	b.gapStart--
	b.slots.Remove(b.gapStart, 0)
	b.slots.Mark(b.gapStart, "frontier")
}

// moveTo puts the cursor before character position, carrying each character it passes across
// the gap.
func (b *gapBuffer) moveTo(position int) {
	for b.gapStart > position {
		// Left: the character before the gap moves to the far end of the gap.
		b.gapStart--
		b.gapEnd--
		code := b.slots.PeekKey(b.gapStart, 0)
		b.slots.Remove(b.gapStart, 0)
		b.slots.PutLabelled(b.gapEnd, code, string(rune(code)))
		b.slots.Mark(b.gapEnd, "idle")
		b.slots.Mark(b.gapStart, "frontier")
	}
	for b.gapStart < position {
		// Right: the character after the gap moves to its near end.
		code := b.slots.PeekKey(b.gapEnd, 0)
		b.slots.Remove(b.gapEnd, 0)
		b.slots.PutLabelled(b.gapStart, code, string(rune(code)))
		b.slots.Mark(b.gapStart, "idle")
		b.slots.Mark(b.gapEnd, "frontier")
		b.gapStart++
		b.gapEnd++
	}
}

// grow moves to an array twice the size, with the new gap at the cursor, when the gap is used up.
func (b *gapBuffer) grow() {
	capacity := b.slots.Count()
	var before, after []int
	for i := 0; i < b.gapStart; i++ {
		before = append(before, b.slots.PeekKey(i, 0))
	}
	for i := b.gapEnd; i < capacity; i++ {
		after = append(after, b.slots.PeekKey(i, 0))
	}
	b.t.Note("The gap is used up: copy the text into " + strconv.Itoa(2*capacity) + " slots")
	capacity *= 2
	b.slots.Resize(capacity)
	for i, code := range before {
		b.slots.PutLabelled(i, code, string(rune(code)))
	}
	b.gapEnd = capacity - len(after)
	for i, code := range after {
		b.slots.PutLabelled(b.gapEnd+i, code, string(rune(code)))
	}
	for i := b.gapStart; i < b.gapEnd; i++ {
		b.slots.Mark(i, "frontier")
	}
}

// length is the number of characters in the text.
func (b *gapBuffer) length() int {
	return b.slots.Count() - (b.gapEnd - b.gapStart)
}

// String is the text, untraced.
func (b *gapBuffer) String() string {
	var text strings.Builder
	for i := 0; i < b.gapStart; i++ {
		text.WriteByte(byte(b.slots.PeekKey(i, 0)))
	}
	for i := b.gapEnd; i < b.slots.Count(); i++ {
		text.WriteByte(byte(b.slots.PeekKey(i, 0)))
	}
	return text.String()
}

// show shows the text with a bar at the cursor, and where the gap is.
func (b *gapBuffer) show() {
	text := b.String()
	b.t.Set("text", text[:b.gapStart]+"|"+text[b.gapStart:])
	if b.gapStart < b.gapEnd {
		b.t.Set("gap", strconv.Itoa(b.gapStart)+".."+strconv.Itoa(b.gapEnd-1))
	} else {
		b.t.Set("gap", "none")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Gap")
	buffer := newGapBuffer(t, input.Get("capacity").Int(), input.Get("text").Str())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		if name == "insert" {
			text := operation.At(1).Str()
			for i := 0; i < len(text); i++ {
				buffer.insert(text[i])
			}
		} else if name == "backspace" {
			for k := 0; k < operation.At(1).Int(); k++ {
				buffer.backspace()
			}
		} else if name == "move" {
			buffer.moveTo(min(operation.At(1).Int(), buffer.length()))
		}
		buffer.show()
	}
}
