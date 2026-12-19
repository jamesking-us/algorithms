package algoviz

// Text is a string of printable ASCII characters, drawn as a row of tiles. Positions count
// from 0 and characters are bytes.
type Text struct {
	t  *Tracer
	id string
	s  string
}

// Text makes a text.
func (t *Tracer) Text(id, text string) *Text {
	t.claim(id, "text")
	t.emit("text.new", "id", id, "text", text)
	return &Text{t: t, id: id, s: text}
}

// Len returns the number of characters.
func (s *Text) Len() int { return len(s.s) }

// Get returns character i, recorded as a read.
func (s *Text) Get(i int) byte {
	s.t.emit("text.get", "id", s.id, "i", i)
	return s.s[i]
}

// Peek returns character i, untraced.
func (s *Text) Peek(i int) byte { return s.s[i] }

// String returns the whole string, untraced.
func (s *Text) String() string { return s.s }

// Equal reports whether character i is the same as character j of other, recorded as a
// comparison. other may be s itself.
func (s *Text) Equal(i int, other *Text, j int) bool {
	s.t.emit("text.compare", "id", s.id, "i", i, "other", other.id, "j", j)
	return s.s[i] == other.s[j]
}

// Align draws this text under another, with its first character below position offset.
func (s *Text) Align(under *Text, offset int) {
	s.t.emit("text.align", "id", s.id, "under", under.id, "offset", offset)
}

// Append adds characters at the end.
func (s *Text) Append(text string) {
	s.s += text
	s.t.emit("text.append", "id", s.id, "text", text)
}

// Splice replaces the count characters from position i with text, which may be empty.
func (s *Text) Splice(i, count int, text string) {
	s.s = s.s[:i] + text + s.s[i+count:]
	s.t.emit("text.splice", "id", s.id, "i", i, "count", count, "text", text)
}

// Set replaces character i.
func (s *Text) Set(i int, c byte) { s.Splice(i, 1, string([]byte{c})) }

// Insert puts characters before position i.
func (s *Text) Insert(i int, text string) { s.Splice(i, 0, text) }

// Remove removes count characters starting at i.
func (s *Text) Remove(i, count int) { s.Splice(i, count, "") }

// Clear removes every character.
func (s *Text) Clear() { s.Splice(0, len(s.s), "") }

// Mark gives character i a state until it is marked again.
func (s *Text) Mark(i int, state string) {
	s.t.emit("text.mark", "id", s.id, "i", i, "state", state)
}

// Range highlights the named inclusive range lo..hi. lo > hi removes it.
func (s *Text) Range(name string, lo, hi int) {
	s.t.emit("text.range", "id", s.id, "name", name, "lo", lo, "hi", hi)
}

// Pointer shows a named index pointer at i. -1 removes it.
func (s *Text) Pointer(name string, i int) {
	s.t.emit("text.pointer", "id", s.id, "name", name, "i", i)
}

// Pegs hold discs of different sizes, as in the Tower of Hanoi. Pegs are numbered from 0.
type Pegs struct {
	t  *Tracer
	id string
	p  [][]int
}

// Pegs makes one peg per name, with discs of sizes 1 to discs stacked on the first, the largest
// at the bottom.
func (t *Tracer) Pegs(id string, names []string, discs int) *Pegs {
	t.claim(id, "pegs")
	p := &Pegs{t: t, id: id, p: make([][]int, len(names))}
	for disc := discs; disc >= 1; disc-- {
		p.p[0] = append(p.p[0], disc)
	}
	t.emit("pegs.new", "id", id, "pegs", names, "discs", discs)
	return p
}

// Count returns the number of pegs.
func (p *Pegs) Count() int { return len(p.p) }

// Height returns the number of discs on a peg.
func (p *Pegs) Height(peg int) int { return len(p.p[peg]) }

// Top returns the size of the top disc on a peg, or 0 if the peg is empty.
func (p *Pegs) Top(peg int) int {
	if len(p.p[peg]) == 0 {
		return 0
	}
	return p.p[peg][len(p.p[peg])-1]
}

// Move moves the top disc of one peg to the top of another. A disc may not go on a smaller one.
func (p *Pegs) Move(source, target int) {
	if len(p.p[source]) == 0 {
		panic("there is no disc to move")
	}
	disc := p.Top(source)
	if len(p.p[target]) > 0 && p.Top(target) < disc {
		panic("a disc may not go on a smaller one")
	}
	p.p[source] = p.p[source][:len(p.p[source])-1]
	p.p[target] = append(p.p[target], disc)
	p.t.emit("pegs.move", "id", p.id, "from", source, "to", target)
}
