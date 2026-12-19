// Earley parsing: decide whether a context-free grammar derives a string, filling one chart column
// of dotted rules per position.
package earleyparser

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// isNonterminal: capital letters are nonterminals; every other character is a terminal.
func isNonterminal(symbol byte) bool {
	return symbol >= 'A' && symbol <= 'Z'
}

// rule is a nonterminal and the non-empty string of symbols it may be replaced by.
type rule struct {
	head byte
	body string
}

// item is a rule, how much of its body has been read, and the position where reading it began.
type item struct {
	rule, dot, origin int
}

// parser holds a grammar given as rules (head, body), where the head is a capital letter and the
// body a non-empty string of symbols. The head of the first rule is the start symbol.
//
// An item is a rule with a dot in its body, saying how much of the body has been read, and an
// origin, the position where reading the rule began. Column k of the chart holds the items that are
// possible after reading the first k characters. The table has one row for each dotted rule and
// one column for each position; a cell lists the origins of the items it holds.
type parser struct {
	rules    []rule
	words    *algoviz.Text
	t        *algoviz.Tracer
	n        int
	firstRow []int // the row of each rule with the dot at the start
	labels   []string
	chart    *algoviz.Grid
	agenda   *algoviz.Stack[string]
	pending  []item    // the agenda's items
	columns  [][]item  // items in the order added
	origins  [][][]int // by row, then column
}

func newParser(rules []rule, words *algoviz.Text, t *algoviz.Tracer) *parser {
	p := &parser{rules: rules, words: words, t: t, n: words.Len()}
	for _, r := range rules {
		p.firstRow = append(p.firstRow, len(p.labels))
		for dot := 0; dot <= len(r.body); dot++ {
			p.labels = append(p.labels, string(r.head)+"→"+r.body[:dot]+"·"+r.body[dot:])
		}
	}
	var positions []string
	for k := 0; k <= p.n; k++ {
		positions = append(positions, strconv.Itoa(k))
	}
	p.chart = t.Table("chart", p.labels, positions)
	p.agenda = t.SymbolStack("agenda")
	p.columns = make([][]item, p.n+1)
	for range p.labels {
		p.origins = append(p.origins, make([][]int, p.n+1))
	}
	return p
}

func (p *parser) row(rule, dot int) int {
	return p.firstRow[rule] + dot
}

func (p *parser) name(rule, dot, origin int) string {
	return "(" + p.labels[p.row(rule, dot)] + ", " + strconv.Itoa(origin) + ")"
}

// add puts an item into a column of the chart, unless it is there already.
func (p *parser) add(rule, dot, origin, column, current int) {
	row := p.row(rule, dot)
	here := p.origins[row][column]
	if slices.Contains(here, origin) {
		return
	}
	here = append(here, origin)
	p.origins[row][column] = here
	p.columns[column] = append(p.columns[column], item{rule, dot, origin})
	sorted := slices.Clone(here)
	slices.Sort(sorted)
	var shown []string
	for _, o := range sorted {
		shown = append(shown, strconv.Itoa(o))
	}
	p.chart.SetText(row, column, strings.Join(shown, ","))
	if column == current {
		p.agenda.Push(p.name(rule, dot, origin))
		p.pending = append(p.pending, item{rule, dot, origin})
	}
}

func (p *parser) parse() bool {
	start := p.rules[0].head
	for r := 0; r < len(p.rules); r++ {
		if p.rules[r].head == start {
			p.add(r, 0, 0, 0, 0)
		}
	}
	for k := 0; k <= p.n; k++ {
		if k > 0 {
			p.words.Pointer("k", k)
			for _, it := range p.columns[k] { // the items the scans put here wait their turn
				p.agenda.Push(p.name(it.rule, it.dot, it.origin))
				p.pending = append(p.pending, it)
			}
		}
		for !p.agenda.Empty() {
			p.agenda.Pop()
			it := p.pending[len(p.pending)-1]
			p.pending = p.pending[:len(p.pending)-1]
			row := p.row(it.rule, it.dot)
			p.chart.Mark(row, k, "active")
			body := p.rules[it.rule].body
			if it.dot == len(body) {
				p.complete(it.rule, it.origin, k)
			} else if isNonterminal(body[it.dot]) {
				p.predict(body[it.dot], k)
			} else if k < p.n {
				p.scan(it.rule, it.dot, it.origin, k)
			}
			p.chart.Mark(row, k, "visited")
		}
		if k < p.n {
			if len(p.columns[k+1]) == 0 {
				p.words.Mark(k, "rejected")
				p.t.Note("No item in column " + strconv.Itoa(k) + " can read '" + string(p.words.Peek(k)) + "': the input is rejected there")
				return false
			}
			p.words.Mark(k, "done")
		}
	}
	return p.accept(start)
}

// predict: the dot is before a nonterminal, so every rule for it may begin here.
func (p *parser) predict(symbol byte, k int) {
	for r := 0; r < len(p.rules); r++ {
		if p.rules[r].head == symbol {
			p.add(r, 0, k, k, k)
		}
	}
}

// scan: the dot is before a terminal; if the next character is that terminal, step over it into
// the next column.
func (p *parser) scan(rule, dot, origin, k int) {
	if p.words.Get(k) == p.rules[rule].body[dot] {
		p.add(rule, dot+1, origin, k+1, k)
	}
}

// complete: a rule was read in full from origin to k, so every item at origin waiting for its head
// steps over it.
func (p *parser) complete(rule, origin, k int) {
	head := p.rules[rule].head
	for _, it := range slices.Clone(p.columns[origin]) {
		body := p.rules[it.rule].body
		if it.dot < len(body) && body[it.dot] == head {
			p.chart.Get(p.row(it.rule, it.dot), origin)
			p.add(it.rule, it.dot+1, it.origin, k, k)
		}
	}
}

// accept: the input is accepted if the last column holds a rule for the start symbol read in full
// from position 0.
func (p *parser) accept(start byte) bool {
	accepted := false
	for r := 0; r < len(p.rules); r++ {
		row := p.row(r, len(p.rules[r].body))
		if p.rules[r].head == start && slices.Contains(p.origins[row][p.n], 0) {
			p.chart.Mark(row, p.n, "path")
			accepted = true
		}
	}
	if accepted {
		p.t.Note("Column " + strconv.Itoa(p.n) + " holds a rule for " + string(start) + " read in full from position 0: the input is accepted")
	} else {
		p.t.Note("Column " + strconv.Itoa(p.n) + " holds no rule for " + string(start) + " read in full from position 0: the input is rejected")
	}
	return accepted
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Being processed")
	t.Legend("visited", "Processed")
	t.Legend("path", "Accepting item")
	var rules []rule
	for _, r := range input.Get("rules").Items() {
		rules = append(rules, rule{r.At(0).Str()[0], r.At(1).Str()})
	}
	words := t.Text("input", input.Get("input").Str())
	p := newParser(rules, words, t)
	accepted := p.parse()
	if accepted {
		t.Set("accepted", "yes")
	} else {
		t.Set("accepted", "no")
	}
}
