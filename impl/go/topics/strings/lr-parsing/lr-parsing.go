// LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
// tokens onto a stack and reducing the top of the stack by a rule whenever the table says so.
package lrparsing

import (
	"cmp"
	"fmt"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// isNonterminal: capital letters are nonterminals; every other character is a terminal.
func isNonterminal(symbol byte) bool { return symbol >= 'A' && symbol <= 'Z' }

// rule is head -> body. A symbol is one character; only the start rule's head, such as E', has two.
type rule struct {
	head, body string
}

// item is a rule with a mark in its body that says how much of it has been read.
type item struct {
	rule, dot int
}

// conflict is two actions wanted by one cell of the table.
type conflict struct {
	state         int
	terminal      byte
	first, second string
}

// table is the SLR(1) parsing table of a grammar.
//
// The grammar is given as rules with a non-empty body; the head of the first is the start symbol S.
// Rule 0, S' -> S, is added in front. A state is a set of items.
//
// action[state][terminal] is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or ""
// (error); goTo[state][nonterminal] is a state or -1. A cell that would need two different actions
// is a conflict.
type table struct {
	t            *algoviz.Tracer
	rules        []rule
	terminals    string
	nonterminals string
	action       [][]string
	goTo         [][]int
	conflicts    []conflict
	states       [][]item
	kernels      [][]item
	moves        [][]move // from each state: the symbol and the state it leads to
	follow       [][]bool
	grid         *algoviz.Grid
}

type move struct {
	symbol byte
	target int
}

func newTable(grammar []rule, t *algoviz.Tracer) *table {
	tb := &table{t: t}
	tb.rules = append(tb.rules, rule{grammar[0].head + "'", grammar[0].head})
	for _, r := range grammar {
		if len(r.head) != 1 || !isNonterminal(r.head[0]) {
			panic("the head of a rule must be one capital letter")
		}
		if r.body == "" || strings.Contains(r.body, "$") {
			panic("the body of a rule must not be empty or contain $, which marks the end of the input")
		}
		if !strings.Contains(tb.nonterminals, r.head) {
			tb.nonterminals += r.head
		}
		tb.rules = append(tb.rules, r)
	}
	for _, r := range grammar {
		for k := 0; k < len(r.body); k++ {
			symbol := r.body[k]
			if !isNonterminal(symbol) && strings.IndexByte(tb.terminals, symbol) < 0 {
				tb.terminals += string(symbol)
			}
			if isNonterminal(symbol) && strings.IndexByte(tb.nonterminals, symbol) < 0 {
				panic(string(symbol) + " has no rule")
			}
		}
	}
	tb.terminals += "$" // the end of the input
	tb.buildStates()
	tb.follow = tb.followSets()
	return tb
}

func (tb *table) ruleText(r int) string { return tb.rules[r].head + " → " + tb.rules[r].body }

// fill writes the table. A move over a terminal is a shift, a move over a nonterminal a goto, and
// an item with the dot at its end a reduction on every terminal that can follow its head. It
// returns the number of conflicts.
func (tb *table) fill() int {
	var rows []string
	for k := range tb.states {
		var items []string
		for _, it := range tb.kernels[k] {
			items = append(items, tb.itemText(it))
		}
		rows = append(rows, strconv.Itoa(k)+": "+strings.Join(items, "  "))
	}
	var columns []string
	symbols := tb.terminals + tb.nonterminals
	for k := 0; k < len(symbols); k++ {
		columns = append(columns, symbols[k:k+1])
	}
	tb.grid = tb.t.Table("table", rows, columns)
	width := len(tb.terminals)
	for k := range tb.states {
		tb.action = append(tb.action, make([]string, len(tb.terminals)))
		goTo := make([]int, len(tb.nonterminals))
		for i := range goTo {
			goTo[i] = -1
		}
		tb.goTo = append(tb.goTo, goTo)
		for _, m := range tb.moves[k] {
			if isNonterminal(m.symbol) {
				column := strings.IndexByte(tb.nonterminals, m.symbol)
				tb.goTo[k][column] = m.target
				tb.grid.Set(k, width+column, m.target)
			} else {
				tb.put(k, strings.IndexByte(tb.terminals, m.symbol), "s"+strconv.Itoa(m.target))
			}
		}
		for _, it := range tb.states[k] {
			if it.dot < len(tb.rules[it.rule].body) {
				continue
			}
			if it.rule == 0 {
				tb.put(k, width-1, "acc")
				continue
			}
			a := strings.Index(tb.nonterminals, tb.rules[it.rule].head)
			for x := 0; x < width; x++ {
				if tb.follow[a][x] {
					tb.put(k, x, "r"+strconv.Itoa(it.rule))
				}
			}
		}
	}
	return len(tb.conflicts)
}

// look records that the parser looks at a cell of the table.
func (tb *table) look(state, column int) { tb.grid.Get(state, column) }

func (tb *table) itemText(it item) string {
	r := tb.rules[it.rule]
	return r.head + "→" + r.body[:it.dot] + "·" + r.body[it.dot:]
}

// closure: a dot before a nonterminal means one of its rules may start here, so add each with the
// dot in front.
func (tb *table) closure(kernel []item) []item {
	items := slices.Clone(kernel)
	for k := 0; k < len(items); k++ {
		body := tb.rules[items[k].rule].body
		dot := items[k].dot
		if dot < len(body) && isNonterminal(body[dot]) {
			for r := 1; r < len(tb.rules); r++ {
				if tb.rules[r].head[0] == body[dot] && !slices.Contains(items, item{r, 0}) {
					items = append(items, item{r, 0})
				}
			}
		}
	}
	return items
}

// nextSymbol is the symbol after the dot of an item, or 0 if the dot is at the end.
func (tb *table) nextSymbol(it item) byte {
	body := tb.rules[it.rule].body
	if it.dot < len(body) {
		return body[it.dot]
	}
	return 0
}

// buildStates makes the LR(0) automaton: from each state, moving the dot over a symbol leads to
// another state.
func (tb *table) buildStates() {
	tb.kernels = append(tb.kernels, []item{{0, 0}})
	tb.states = append(tb.states, tb.closure(tb.kernels[0]))
	for k := 0; k < len(tb.states); k++ {
		items := tb.states[k]
		var symbols []byte
		for _, it := range items {
			symbol := tb.nextSymbol(it)
			if symbol != 0 && !slices.Contains(symbols, symbol) {
				symbols = append(symbols, symbol)
			}
		}
		var moves []move
		for _, symbol := range symbols {
			var kernel []item
			for _, it := range items {
				if tb.nextSymbol(it) == symbol {
					kernel = append(kernel, item{it.rule, it.dot + 1})
				}
			}
			slices.SortFunc(kernel, func(a, b item) int {
				return cmp.Or(cmp.Compare(a.rule, b.rule), cmp.Compare(a.dot, b.dot))
			})
			known := slices.IndexFunc(tb.kernels, func(other []item) bool { return slices.Equal(other, kernel) })
			if known < 0 {
				tb.kernels = append(tb.kernels, kernel)
				tb.states = append(tb.states, tb.closure(kernel))
				known = len(tb.kernels) - 1
			}
			moves = append(moves, move{symbol, known})
		}
		tb.moves = append(tb.moves, moves)
	}
}

// followSets: follow[A][a] says terminal a can come directly after nonterminal A in some sentence.
//
// No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
// itself, a nonterminal with whatever the first symbol of one of its rules starts with.
func (tb *table) followSets() [][]bool {
	count := len(tb.nonterminals)
	width := len(tb.terminals)
	grid := func() [][]bool {
		out := make([][]bool, count)
		for i := range out {
			out[i] = make([]bool, width)
		}
		return out
	}
	first := grid()
	changed := true
	for changed {
		changed = false
		for r := 1; r < len(tb.rules); r++ {
			a := strings.Index(tb.nonterminals, tb.rules[r].head)
			start := tb.rules[r].body[0]
			for x := 0; x < width; x++ {
				var starts bool
				if isNonterminal(start) {
					starts = first[strings.IndexByte(tb.nonterminals, start)][x]
				} else {
					starts = start == tb.terminals[x]
				}
				if starts && !first[a][x] {
					first[a][x] = true
					changed = true
				}
			}
		}
	}
	follow := grid()
	follow[0][width-1] = true // the end of the input can follow the start symbol
	changed = true
	for changed {
		changed = false
		for r := 1; r < len(tb.rules); r++ {
			body := tb.rules[r].body
			a := strings.Index(tb.nonterminals, tb.rules[r].head)
			for k := 0; k < len(body); k++ {
				if !isNonterminal(body[k]) {
					continue
				}
				b := strings.IndexByte(tb.nonterminals, body[k])
				for x := 0; x < width; x++ {
					var after bool
					if k+1 == len(body) {
						after = follow[a][x]
					} else if isNonterminal(body[k+1]) {
						after = first[strings.IndexByte(tb.nonterminals, body[k+1])][x]
					} else {
						after = body[k+1] == tb.terminals[x]
					}
					if after && !follow[b][x] {
						follow[b][x] = true
						changed = true
					}
				}
			}
		}
	}
	return follow
}

// put enters an action. A cell that already holds another one is a conflict; the first stays.
func (tb *table) put(state, column int, wanted string) {
	existing := tb.action[state][column]
	if existing == "" {
		tb.action[state][column] = wanted
		tb.grid.SetText(state, column, wanted)
		return
	}
	tb.conflicts = append(tb.conflicts, conflict{state, tb.terminals[column], existing, wanted})
	tb.grid.SetText(state, column, existing[:1]+"/"+wanted[:1])
	tb.grid.Mark(state, column, "target")
	var both string
	switch {
	case existing == "acc":
		both = "accept"
	case existing[0] == 's':
		both = "shift"
	default:
		both = "reduce by " + tb.ruleText(number(existing[1:]))
	}
	tb.t.Note(fmt.Sprintf("Conflict in state %d on %c: %s, or reduce by %s? One lookahead token cannot decide",
		state, tb.terminals[column], both, tb.ruleText(number(wanted[1:]))))
}

func number(text string) int {
	n, err := strconv.Atoi(text)
	if err != nil {
		panic(err)
	}
	return n
}

// tree is a node of the parse tree: a symbol and, for a nonterminal, the nodes of the rule's body.
type tree struct {
	symbol string
	kids   []*tree
	view   *algoviz.Node
}

// parser is a shift-reduce parser driven by a table without conflicts.
type parser struct {
	table   *table
	words   *algoviz.Text // the input with the end marker $ after it
	t       *algoviz.Tracer
	errorAt int
	root    *tree
}

// parse: the state on top of the stack and the next token select an action, until the table says
// accept or has no entry. It returns whether the input is a sentence of the grammar.
func (p *parser) parse() bool {
	states := p.t.Stack("states")
	symbols := p.t.SymbolStack("symbols")
	nodes := p.t.Nodes("parse tree", "tree")
	var forest []*tree // the tree of each symbol on the stack
	width := len(p.table.terminals)
	states.Push(0)
	position := 0
	for {
		p.words.Pointer("next", position)
		token := p.words.Peek(position)
		state := states.Top()
		column := strings.IndexByte(p.table.terminals, token)
		action := ""
		if column != -1 {
			p.table.look(state, column)
			action = p.table.action[state][column]
		}
		if action == "acc" {
			p.root = forest[len(forest)-1]
			p.root.view.Mark("done")
			p.t.Note("The whole input has been reduced to the start symbol: accepted")
			return true
		}
		if action == "" {
			p.errorAt = position
			p.words.Mark(position, "target")
			var expected []string
			for x := 0; x < width; x++ {
				if p.table.action[state][x] != "" {
					expected = append(expected, p.table.terminals[x:x+1])
				}
			}
			seen := "'" + string(token) + "'"
			if position == p.words.Len()-1 {
				seen = "the end of the input"
			}
			p.t.Note(fmt.Sprintf("Syntax error at position %d: found %s, expected %s",
				position+1, seen, strings.Join(expected, " or ")))
			return false
		}
		if action[0] == 's' {
			symbol := string(token)
			symbols.Push(symbol)
			states.Push(number(action[1:]))
			forest = append(forest, &tree{symbol, nil, nodes.Create(0, symbol)})
			p.words.Mark(position, "done")
			position++
			continue
		}
		r := number(action[1:])
		head := p.table.rules[r].head
		length := len(p.table.rules[r].body)
		p.t.Set("reduce", p.table.ruleText(r))
		kids := slices.Clone(forest[len(forest)-length:])
		for k := 0; k < length; k++ {
			symbols.Pop()
			states.Pop()
			forest = forest[:len(forest)-1]
		}
		parent := &tree{head, kids, nodes.Create(0, head)}
		for k := 0; k < length; k++ {
			parent.view.SetChild(strconv.Itoa(k), kids[k].view)
		}
		exposed := states.Top()
		gotoColumn := strings.Index(p.table.nonterminals, head)
		p.table.look(exposed, width+gotoColumn)
		symbols.Push(head)
		states.Push(p.table.goTo[exposed][gotoColumn])
		forest = append(forest, parent)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Conflict or syntax error")
	t.Legend("done", "Read")
	var rules []rule
	for _, r := range input.Get("rules").Items() {
		rules = append(rules, rule{r.At(0).Str(), r.At(1).Str()})
	}
	if len(rules) == 0 {
		panic("a grammar needs at least one rule")
	}
	sentence := input.Get("input").Str()
	if strings.Contains(sentence, "$") {
		panic("$ marks the end of the input and cannot be part of it")
	}
	words := t.Text("input", sentence+"$")
	tb := newTable(rules, t)
	for r := 1; r < len(tb.rules); r++ {
		t.Set("rule "+strconv.Itoa(r), tb.ruleText(r))
	}
	conflicts := tb.fill()
	if conflicts > 0 {
		plural := "s"
		if conflicts == 1 {
			plural = ""
		}
		t.Note(fmt.Sprintf("%d conflict%s: a cell of the table would need two actions, so the grammar is not "+
			"SLR(1) and no parser can be built from it", conflicts, plural))
		t.Set("accepted", "no parser")
		return
	}
	p := &parser{table: tb, words: words, t: t, errorAt: -1}
	accepted := p.parse()
	if accepted {
		t.Set("accepted", "yes")
	} else {
		t.Set("accepted", "no")
	}
}
