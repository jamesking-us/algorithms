// Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
// applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new.
package datalogevaluation

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// atom is relation(term, ...). A term is the number of a constant, or -1 - v for variable number v.
type atom struct {
	relation int
	terms    []int
}

// rule is head :- body. Every variable of the head also appears in the body.
type rule struct {
	head      atom
	body      []atom
	variables int
}

func contains(facts [][]int, fact []int) bool {
	for _, known := range facts {
		if slices.Equal(known, fact) {
			return true
		}
	}
	return false
}

// text is relation(term, ...) as text.
func text(source algoviz.JSON) string {
	terms := []string{}
	for k := 1; k < source.Len(); k++ {
		terms = append(terms, source.At(k).Str())
	}
	return source.At(0).Str() + "(" + strings.Join(terms, ", ") + ")"
}

// engine holds facts and rules about the functions of a call graph.
//
// Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v). facts[r] lists
// the tuples of relation r in the order they were added; a relation is derived if it is the head of some
// rule. Derived relations with two columns are shown as tables, those with one column as marks on the
// nodes.
type engine struct {
	graph        *algoviz.Graph
	t            *algoviz.Tracer
	n            int
	relations    []string
	arity        []int
	base         [][][]int // the facts given, by relation
	edgeRelation int
	rules        []rule
	ruleText     []string
	queryNames   []string // the variables of the query
	query        atom
	tables       []*algoviz.Grid
	facts        [][][]int
	firings      *algoviz.Grid
	roundsShown  int
}

func newEngine(graph *algoviz.Graph, input algoviz.JSON, t *algoviz.Tracer) *engine {
	e := &engine{graph: graph, t: t, n: graph.Size()}
	e.edgeRelation = e.relation(input.Get("edge_relation").Str(), 2)
	for _, edge := range graph.Edges() {
		fact := []int{edge.U, edge.V}
		if !contains(e.base[e.edgeRelation], fact) {
			e.base[e.edgeRelation] = append(e.base[e.edgeRelation], fact)
		}
	}
	for _, fact := range input.Get("facts").Items() {
		r := e.relation(fact.At(0).Str(), fact.Len()-1)
		constants := make([]int, fact.Len()-1)
		for k := 1; k < fact.Len(); k++ {
			constants[k-1] = e.constant(fact.At(k).Str())
		}
		if !contains(e.base[r], constants) { // a relation is a set: a fact given twice counts once
			e.base[r] = append(e.base[r], constants)
		}
	}
	for _, spec := range input.Get("rules").Items() {
		names := []string{}
		body := []atom{}
		parts := []string{}
		for _, part := range spec.Get("body").Items() {
			body = append(body, e.atom(part, &names))
			parts = append(parts, text(part))
		}
		bound := len(names)
		head := e.atom(spec.Get("head"), &names)
		if len(names) > bound {
			panic("a variable of the head must appear in the body")
		}
		e.rules = append(e.rules, rule{head, body, len(names)})
		e.ruleText = append(e.ruleText, text(spec.Get("head"))+" :- "+strings.Join(parts, ", "))
	}
	e.query = e.atom(input.Get("query"), &e.queryNames)
	derived := make([]bool, len(e.relations))
	for _, r := range e.rules {
		derived[r.head.relation] = true
	}
	labels := []string{}
	for u := 0; u < e.n; u++ {
		labels = append(labels, graph.Label(u))
	}
	e.tables = make([]*algoviz.Grid, len(e.relations))
	for r := 0; r < len(e.relations); r++ {
		if derived[r] && e.arity[r] == 2 {
			e.tables[r] = t.Table(e.relations[r], labels, labels)
		}
		if !derived[r] && e.arity[r] == 1 {
			for _, fact := range e.base[r] {
				graph.MarkNode(fact[0], "target")
			}
		}
	}
	methods := input.Get("methods").Strs()
	e.firings = t.Table("rule firings", []string{}, methods)
	return e
}

func (e *engine) relation(name string, terms int) int {
	if !slices.Contains(e.relations, name) {
		e.relations = append(e.relations, name)
		e.arity = append(e.arity, terms)
		e.base = append(e.base, [][]int{})
	}
	r := slices.Index(e.relations, name)
	if e.arity[r] != terms {
		panic(name + " is used with " + strconv.Itoa(terms) + " and with " + strconv.Itoa(e.arity[r]) + " terms")
	}
	return r
}

func (e *engine) constant(name string) int {
	for u := 0; u < e.n; u++ {
		if e.graph.Label(u) == name {
			return u
		}
	}
	panic(name + " is not a function of the graph")
}

// atom reads an atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable.
func (e *engine) atom(source algoviz.JSON, names *[]string) atom {
	terms := make([]int, source.Len()-1)
	for k := 1; k < source.Len(); k++ {
		term := source.At(k).Str()
		if term[0] >= 'A' && term[0] <= 'Z' {
			if !slices.Contains(*names, term) {
				*names = append(*names, term)
			}
			terms[k-1] = -1 - slices.Index(*names, term)
		} else {
			terms[k-1] = e.constant(term)
		}
	}
	return atom{e.relation(source.At(0).Str(), source.Len()-1), terms}
}

// matches is every way to satisfy the body of a rule, as the values of its variables. Body atom k may
// only use the facts of its relation numbered ranges[k][0] up to ranges[k][1].
func (e *engine) matches(r rule, ranges [][2]int) [][]int {
	unbound := make([]int, r.variables)
	for i := range unbound {
		unbound[i] = -1
	}
	partial := [][]int{unbound}
	for k := 0; k < len(r.body); k++ {
		a := r.body[k]
		extended := [][]int{}
		for _, binding := range partial {
			for index := ranges[k][0]; index < ranges[k][1]; index++ {
				fact := e.facts[a.relation][index]
				values := slices.Clone(binding)
				fits := true
				for position := 0; position < len(fact) && fits; position++ {
					term := a.terms[position]
					if term >= 0 {
						fits = term == fact[position]
					} else if values[-1-term] == -1 {
						values[-1-term] = fact[position]
					} else {
						fits = values[-1-term] == fact[position]
					}
				}
				if fits {
					extended = append(extended, values)
				}
			}
		}
		partial = extended
	}
	return partial
}

// ground is the constants an atom stands for once its variables have values.
func ground(a atom, values []int) []int {
	fact := make([]int, len(a.terms))
	for k := 0; k < len(fact); k++ {
		term := a.terms[k]
		if term >= 0 {
			fact[k] = term
		} else {
			fact[k] = values[-1-term]
		}
	}
	return fact
}

// fire is one firing: the body is satisfied, so the head follows. It is new only if it is neither a
// known fact nor already derived in this round.
func (e *engine) fire(r rule, values []int, round int, fresh [][][]int, again bool) {
	for _, a := range r.body {
		if a.relation == e.edgeRelation {
			edge := ground(a, values)
			e.graph.Inspect(edge[0], edge[1])
			break
		}
	}
	rel := r.head.relation
	fact := ground(r.head, values)
	table := e.tables[rel]
	if contains(e.facts[rel], fact) || contains(fresh[rel], fact) {
		if table != nil {
			table.Get(fact[0], fact[1]) // derived before: this firing was wasted work
		}
		return
	}
	fresh[rel] = append(fresh[rel], fact)
	if table != nil {
		if again {
			table.Mark(fact[0], fact[1], "done")
		} else {
			table.Set(fact[0], fact[1], round)
		}
	} else if e.arity[rel] == 1 {
		e.graph.MarkNode(fact[0], "frontier")
	}
}

// record writes the number of firings of a round into the table of counts.
func (e *engine) record(round, column, count int) {
	if round > e.roundsShown {
		e.firings.AddRow("round " + strconv.Itoa(round))
		e.roundsShown = round
	}
	e.firings.Set(round-1, column, count)
}

// evaluate applies the rules round after round until a round derives nothing new. Returns the number of
// rule firings.
//
// Naive: every body atom ranges over all facts known at the start of the round. Semi-naive: a rule is run
// once for each body atom, with that atom restricted to the facts derived in the round before, the atoms
// before it over all facts and the atoms after it over the older facts only, so that no combination of
// facts is ever joined twice.
func (e *engine) evaluate(semiNaive bool, column int) int {
	e.facts = nil
	for _, given := range e.base {
		e.facts = append(e.facts, slices.Clone(given))
	}
	old := make([]int, len(e.relations)) // facts numbered below old[r] were known before the last round
	total := 0
	round := 0
	for {
		round++
		e.t.Set("round", round)
		known := make([]int, len(e.relations))
		fresh := make([][][]int, len(e.relations))
		for r := 0; r < len(e.relations); r++ {
			known[r] = len(e.facts[r])
		}
		count := 0
		for _, rl := range e.rules {
			atoms := len(rl.body)
			if !semiNaive {
				ranges := make([][2]int, atoms)
				for k := 0; k < atoms; k++ {
					ranges[k] = [2]int{0, known[rl.body[k].relation]}
				}
				for _, values := range e.matches(rl, ranges) {
					count++
					e.fire(rl, values, round, fresh, column > 0)
				}
				continue
			}
			for freshAtom := 0; freshAtom < atoms; freshAtom++ {
				ranges := make([][2]int, atoms)
				for k := 0; k < atoms; k++ {
					r := rl.body[k].relation
					if k < freshAtom {
						ranges[k] = [2]int{0, known[r]}
					} else if k == freshAtom {
						ranges[k] = [2]int{old[r], known[r]}
					} else {
						ranges[k] = [2]int{0, old[r]}
					}
				}
				for _, values := range e.matches(rl, ranges) {
					count++
					e.fire(rl, values, round, fresh, column > 0)
				}
			}
		}
		e.record(round, column, count)
		total += count
		added := 0
		for r := 0; r < len(e.relations); r++ {
			old[r] = known[r]
			e.facts[r] = append(e.facts[r], fresh[r]...)
			added += len(fresh[r])
		}
		if added == 0 {
			break
		}
	}
	e.t.Set("round", nil)
	return total
}

// answer is the facts that fit the query, as the values of its variables.
func (e *engine) answer() []string {
	answers := []string{}
	for _, fact := range e.facts[e.query.relation] {
		values := make([]int, len(e.queryNames))
		for i := range values {
			values[i] = -1
		}
		fits := true
		for position := 0; position < len(fact); position++ {
			term := e.query.terms[position]
			if term >= 0 {
				fits = fits && term == fact[position]
			} else if values[-1-term] == -1 {
				values[-1-term] = fact[position]
			} else {
				fits = fits && values[-1-term] == fact[position]
			}
		}
		if !fits {
			continue
		}
		if e.tables[e.query.relation] != nil {
			e.tables[e.query.relation].Mark(fact[0], fact[1], "path")
		}
		if len(values) > 0 {
			e.graph.MarkNode(values[0], "path")
		}
		names := []string{}
		for _, value := range values {
			names = append(names, e.graph.Label(value))
		}
		answers = append(answers, strings.Join(names, " "))
	}
	return answers
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Derived fact about the function")
	t.Legend("done", "Derived again by the second method")
	t.Legend("path", "Answers the query")
	graph := t.Graph("functions", input.Get("functions"))
	e := newEngine(graph, input, t)
	for _, fact := range input.Get("facts").Items() {
		if fact.Len() == 2 {
			t.Legend("target", fact.At(0).Str()+" (given)")
			break
		}
	}
	for k := 0; k < len(e.ruleText); k++ {
		t.Set("rule "+strconv.Itoa(k+1), e.ruleText[k])
	}
	methods := input.Get("methods").Strs()
	totals := []int{}
	for column := 0; column < len(methods); column++ {
		method := methods[column]
		if column > 0 {
			t.Note("The same facts and rules again, this time " + method +
				": a cell is marked when its fact is derived")
		}
		totals = append(totals, e.evaluate(method == "semi-naive", column))
	}
	row := e.firings.AddRow("total")
	for column := 0; column < len(totals); column++ {
		e.firings.Set(row, column, totals[column])
	}
	answers := e.answer()
	query := text(input.Get("query"))
	if len(answers) == 0 {
		t.Note(query + " holds for nothing")
	} else if answers[0] == "" {
		t.Note(query + " holds")
	} else {
		t.Note(query + " holds for " + strings.Join(answers, ", "))
	}
	if len(totals) == 2 {
		t.Note("Both methods derive the same facts in the same rounds: " + methods[0] + " fired rules " +
			strconv.Itoa(totals[0]) + " times, " + methods[1] + " " + strconv.Itoa(totals[1]) + " times")
	}
}
