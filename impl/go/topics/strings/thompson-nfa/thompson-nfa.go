// Regular expressions by Thompson's construction: compile the expression to an NFA, then follow
// every path at once.
package thompsonnfa

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

type kind int

const (
	kindChar kind = iota
	kindCat
	kindAlt
	kindStar
	kindPlus
	kindOpt
)

// tree is a node of the expression's syntax tree.
type tree struct {
	kind        kind
	at          int // where its character or operator stands in the expression; -1 for CAT
	left, right *tree
	state       int // the state made for it; CAT makes none
	width       int // the room its states take in the drawing: columns,
	height      int // and half rows
}

func newTree(k kind, at int, left, right *tree) *tree {
	tr := &tree{kind: k, at: at, left: left, right: right, state: -1}
	switch k {
	case kindChar:
		tr.width = 1
		tr.height = 2
	case kindCat: // side by side
		tr.width = left.width + right.width
		tr.height = max(left.height, right.height)
	case kindAlt: // the split state, then one side above the other
		tr.width = 1 + max(left.width, right.width)
		tr.height = left.height + right.height
	default: // a repetition: the split state under the body
		tr.width = left.width
		tr.height = left.height + 2
	}
	return tr
}

// parser reads an expression made of characters, `|`, `*`, `+`, `?` and parentheses.
//
// alternation = sequence { "|" sequence };  sequence = repeat { repeat };
// repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
// The expression is taken to be well formed.
type parser struct {
	source string
	pos    int
}

// peek is the next character, or 0 at the end.
func (p *parser) peek() byte {
	if p.pos < len(p.source) {
		return p.source[p.pos]
	}
	return 0
}

func (p *parser) alternation() *tree {
	tr := p.sequence()
	for p.peek() == '|' {
		at := p.pos
		p.pos++
		right := p.sequence()
		tr = newTree(kindAlt, at, tr, right)
	}
	return tr
}

func (p *parser) sequence() *tree {
	tr := p.repeat()
	for p.peek() != 0 && p.peek() != '|' && p.peek() != ')' {
		right := p.repeat()
		tr = newTree(kindCat, -1, tr, right)
	}
	return tr
}

func (p *parser) repeat() *tree {
	tr := p.atom()
	for p.peek() == '*' || p.peek() == '+' || p.peek() == '?' {
		var k kind
		switch p.peek() {
		case '*':
			k = kindStar
		case '+':
			k = kindPlus
		default:
			k = kindOpt
		}
		tr = newTree(k, p.pos, tr, nil)
		p.pos++
	}
	return tr
}

func (p *parser) atom() *tree {
	if p.peek() == '(' {
		p.pos++
		tr := p.alternation()
		p.pos++ // the closing parenthesis
		return tr
	}
	tr := newTree(kindChar, p.pos, nil, nil)
	p.pos++
	return tr
}

// exit is a loose arrow: which 0 is the state's arrow out; which 1 is out1.
type exit struct {
	state, which int
}

// fragment is a piece of the machine under construction: where it starts, and its arrows that lead
// nowhere yet.
type fragment struct {
	start int
	exits []exit
}

// nfa is the machine. States are numbered from 0 in the order they are made.
//
// A character state reads its character and moves on along out. A split state reads nothing and
// moves on along both out and out1. The accepting state has no arrow.
type nfa struct {
	regex  *algoviz.Text
	graph  *algoviz.Graph
	label  []string // what a state shows: its character, its operator, or "ok"
	reads  []byte   // the character a state reads, or 0 if it reads nothing
	out    []int
	out1   []int
	column []int // where the state is drawn
	row    []int
	seen   []int // the last step at which each state was reached
	start  int
	accept int
}

func newNfa(regex *algoviz.Text, t *algoviz.Tracer) *nfa {
	m := &nfa{regex: regex}
	source := regex.String()
	tr := (&parser{source: source}).alternation()
	whole := m.build(tr, source)
	m.accept = m.addState("ok", 0, -1)
	m.patch(whole.exits, m.accept)
	m.start = whole.start

	m.place(tr, 0, 0)
	m.column[m.accept] = tr.width
	m.row[m.accept] = tr.height / 2
	m.graph = t.Graph("nfa", m.drawing(tr.width, tr.height))
	t.Note("A letter state reads its letter and moves on; an operator state moves on without reading")
	m.seen = make([]int, len(m.label))
	for i := range m.seen {
		m.seen[i] = -1
	}
	return m
}

func (m *nfa) addState(shown string, read byte, at int) int {
	m.label = append(m.label, shown)
	m.reads = append(m.reads, read)
	m.out = append(m.out, -1)
	m.out1 = append(m.out1, -1)
	m.column = append(m.column, 0)
	m.row = append(m.row, 0)
	if at >= 0 {
		m.regex.Mark(at, "done")
	}
	return len(m.label) - 1
}

// patch points every loose arrow at the target.
func (m *nfa) patch(exits []exit, target int) {
	for _, e := range exits {
		if e.which == 0 {
			m.out[e.state] = target
		} else {
			m.out1[e.state] = target
		}
	}
}

// build is Thompson's construction: one case for each kind of node, working upwards from the
// characters.
func (m *nfa) build(tr *tree, source string) fragment {
	if tr.kind == kindChar {
		state := m.addState(source[tr.at:tr.at+1], source[tr.at], tr.at)
		tr.state = state
		return fragment{state, []exit{{state, 0}}}
	}
	left := m.build(tr.left, source)
	if tr.kind == kindCat { // left, then right
		right := m.build(tr.right, source)
		m.patch(left.exits, right.start)
		return fragment{left.start, right.exits}
	}
	if tr.kind == kindAlt { // a split state chooses left or right
		right := m.build(tr.right, source)
		state := m.addState("|", 0, tr.at)
		tr.state = state
		m.out[state] = left.start
		m.out1[state] = right.start
		exits := slices.Clone(left.exits)
		exits = append(exits, right.exits...)
		return fragment{state, exits}
	}
	// The three repetitions: a split state either enters the body or leaves.
	state := m.addState(source[tr.at:tr.at+1], 0, tr.at)
	tr.state = state
	m.out[state] = left.start
	if tr.kind == kindOpt { // the body once, or not at all
		exits := slices.Clone(left.exits)
		exits = append(exits, exit{state, 1})
		return fragment{state, exits}
	}
	m.patch(left.exits, state) // after the body, back to the choice
	if tr.kind == kindStar {   // the choice comes first: the body may be skipped
		return fragment{state, []exit{{state, 1}}}
	}
	return fragment{left.start, []exit{{state, 1}}} // plus: the body comes first
}

// place lays the states out left to right in the order the text meets them, in a box whose corner
// is given.
//
// The two sides of an alternation go above one another, and the split state of a repetition goes
// under the body it repeats.
func (m *nfa) place(tr *tree, atColumn, atRow int) {
	switch tr.kind {
	case kindChar:
		m.column[tr.state] = atColumn
		m.row[tr.state] = atRow + 1
	case kindCat:
		m.place(tr.left, atColumn, atRow+(tr.height-tr.left.height)/2)
		m.place(tr.right, atColumn+tr.left.width, atRow+(tr.height-tr.right.height)/2)
	case kindAlt:
		m.column[tr.state] = atColumn
		m.row[tr.state] = atRow + tr.height/2
		m.place(tr.left, atColumn+1, atRow)
		m.place(tr.right, atColumn+1, atRow+tr.left.height)
	default:
		m.place(tr.left, atColumn, atRow)
		if tr.kind == kindPlus {
			m.column[tr.state] = atColumn + tr.width - 1
		} else {
			m.column[tr.state] = atColumn
		}
		m.row[tr.state] = atRow + tr.left.height + 1
	}
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

// drawing is the machine in the standard graph shape. A node's label is what the state reads, or
// its operator.
func (m *nfa) drawing(columns, rows int) algoviz.JSON {
	var nodes []string
	var edges []string
	for s := 0; s < len(m.label); s++ {
		x := 0.04 + 0.92*float64(m.column[s])/float64(columns)
		y := 0.5 + 0.4*float64(2*m.row[s]-rows)/float64(max(1, rows-2))
		shown := strings.ReplaceAll(strings.ReplaceAll(m.label[s], "\\", "\\\\"), "\"", "\\\"")
		nodes = append(nodes, "{\"label\": \""+shown+"\", \"x\": "+number(x)+", \"y\": "+number(y)+"}")
		if m.out[s] >= 0 {
			edges = append(edges, "["+strconv.Itoa(s)+", "+strconv.Itoa(m.out[s])+"]")
		}
		if m.out1[s] >= 0 {
			edges = append(edges, "["+strconv.Itoa(s)+", "+strconv.Itoa(m.out1[s])+"]")
		}
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") +
		"], \"edges\": [" + strings.Join(edges, ", ") + "]}")
}

// reach adds a state to the set being gathered. A split state is passed through at once, along both
// arrows.
func (m *nfa) reach(state, step int, reached *[]int) {
	if m.seen[state] == step {
		return
	}
	m.seen[state] = step
	if m.out1[state] >= 0 { // only split states have a second arrow
		m.graph.Inspect(state, m.out[state])
		m.reach(m.out[state], step, reached)
		m.graph.Inspect(state, m.out1[state])
		m.reach(m.out1[state], step, reached)
		return
	}
	*reached = append(*reached, state)
	m.graph.MarkNode(state, "frontier")
}

// matches says whether the expression matches the whole text. It keeps the set of states the
// machine could be in.
func (m *nfa) matches(text *algoviz.Text, t *algoviz.Tracer) bool {
	var current []int
	m.reach(m.start, 0, &current)
	for _, state := range current {
		m.graph.MarkNode(state, "active")
	}
	t.Set("active", len(current))
	for i := 0; i < text.Len(); i++ {
		text.Pointer("i", i)
		letter := text.Get(i)
		var reached []int
		for _, state := range current {
			if m.reads[state] == letter {
				m.graph.Inspect(state, m.out[state])
				m.reach(m.out[state], i+1, &reached)
			}
		}
		for _, state := range current {
			if m.seen[state] != i+1 {
				m.graph.MarkNode(state, "idle")
			}
		}
		for _, state := range reached {
			m.graph.MarkNode(state, "active")
		}
		current = reached
		t.Set("active", len(current))
		if len(current) == 0 {
			t.Note("No state is left: no text that begins like this can match")
			return false
		}
	}
	if slices.Contains(current, m.accept) {
		m.graph.MarkNode(m.accept, "done")
		t.Note("The text has been read and ok is among the states: it matches")
		return true
	}
	t.Note("The text has been read and ok is not among the states: no match")
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	regex := t.Text("regex", input.Get("regex").Str())
	text := t.Text("text", input.Get("text").Str())
	text.Align(regex, 0) // one picture: the text under the expression
	m := newNfa(regex, t)
	m.matches(text, t)
}
