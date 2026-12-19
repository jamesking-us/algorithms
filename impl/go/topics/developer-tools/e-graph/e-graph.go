// E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
// in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest.
package egraph

import (
	"maps"
	"strconv"
	"strings"

	"algoviz"
)

// unknown is the cost of a class no term has been found for yet.
const unknown = 1_000_000

// term is an expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts
// with `?` is a pattern variable, which matches anything.
type term struct {
	op   string
	kids []*term
}

func (t *term) isVariable() bool {
	return strings.HasPrefix(t.op, "?")
}

// reader reads terms from a list of tokens, one after the other.
type reader struct {
	tokens []string
	at     int
}

func (r *reader) done() bool {
	return r.at == len(r.tokens)
}

// read is the term that starts at the current token; the reader moves to the token after it.
func (r *reader) read() *term {
	if r.done() || r.tokens[r.at] == ")" {
		panic("a term is missing")
	}
	if r.tokens[r.at] != "(" {
		r.at++
		return &term{r.tokens[r.at-1], []*term{}}
	}
	if r.at+1 >= len(r.tokens) || r.tokens[r.at+1] == "(" || r.tokens[r.at+1] == ")" {
		panic("an operator is missing")
	}
	tm := &term{r.tokens[r.at+1], []*term{}}
	r.at += 2
	for !r.done() && r.tokens[r.at] != ")" {
		tm.kids = append(tm.kids, r.read())
	}
	if r.done() {
		panic("a closing bracket is missing")
	}
	r.at++
	return tm
}

// parse: `(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf.
func parse(source string) *term {
	tokens := []string{}
	spaced := strings.ReplaceAll(strings.ReplaceAll(source, "(", " ( "), ")", " ) ")
	for _, token := range strings.Split(spaced, " ") {
		if token != "" {
			tokens = append(tokens, token)
		}
	}
	r := &reader{tokens: tokens}
	tm := r.read()
	if !r.done() {
		panic("there is text after the end of the term")
	}
	return tm
}

func show(tm *term) string {
	if len(tm.kids) == 0 {
		return tm.op
	}
	parts := []string{}
	for _, kid := range tm.kids {
		if len(kid.kids) == 0 {
			parts = append(parts, show(kid))
		} else {
			parts = append(parts, "("+show(kid)+")")
		}
	}
	return strings.Join(parts, " "+tm.op+" ")
}

func same(a, b *term) bool {
	if a.op != b.op || len(a.kids) != len(b.kids) {
		return false
	}
	for k := 0; k < len(a.kids); k++ {
		if !same(a.kids[k], b.kids[k]) {
			return false
		}
	}
	return true
}

type rule struct {
	name string
	lhs  *term
	rhs  *term
}

// costOf is what one operator costs; anything the table does not list, such as a leaf, costs 1.
func costOf(op string, costs algoviz.JSON) int {
	if costs.Has(op) {
		return costs.Get(op).Int()
	}
	return 1
}

func termCost(tm *term, costs algoviz.JSON) int {
	cost := costOf(tm.op, costs)
	for _, kid := range tm.kids {
		cost += termCost(kid, costs)
	}
	return cost
}

// termSize is the number of operators and leaves in a term.
func termSize(tm *term) int {
	size := 1
	for _, kid := range tm.kids {
		size += termSize(kid)
	}
	return size
}

// -- rewriting one term at a time ------------------------------------------------------

// matchTerm tells whether the pattern fits the term, binding the pattern's variables in `bound`.
func matchTerm(pattern, tm *term, bound map[string]*term) bool {
	if pattern.isVariable() {
		if b, ok := bound[pattern.op]; ok {
			return same(b, tm)
		}
		bound[pattern.op] = tm
		return true
	}
	if pattern.op != tm.op || len(pattern.kids) != len(tm.kids) {
		return false
	}
	for k := 0; k < len(pattern.kids); k++ {
		if !matchTerm(pattern.kids[k], tm.kids[k], bound) {
			return false
		}
	}
	return true
}

func substitute(pattern *term, bound map[string]*term) *term {
	if pattern.isVariable() {
		return bound[pattern.op]
	}
	kids := []*term{}
	for _, kid := range pattern.kids {
		kids = append(kids, substitute(kid, bound))
	}
	return &term{pattern.op, kids}
}

// rewriteFirst applies the rule at the first place it fits, looking at a term before its arguments.
func rewriteFirst(tm *term, r rule) *term {
	bound := map[string]*term{}
	if matchTerm(r.lhs, tm, bound) {
		return substitute(r.rhs, bound)
	}
	for k := 0; k < len(tm.kids); k++ {
		changed := rewriteFirst(tm.kids[k], r)
		if changed != nil {
			kids := append([]*term{}, tm.kids...)
			kids[k] = changed
			return &term{tm.op, kids}
		}
	}
	return nil
}

// greedy rewrites destructively: at each step apply the first rule in the list that fits anywhere, and
// forget the term it replaced. Stops when no rule fits or after maxSteps steps.
func greedy(tm *term, rules []rule, maxSteps int, t *algoviz.Tracer) *term {
	strip := t.Text("rewriting", strings.ReplaceAll(show(tm), " ", ""))
	for step := 1; step <= maxSteps; step++ {
		var changed *term
		for _, r := range rules {
			changed = rewriteFirst(tm, r)
			if changed != nil {
				t.Set("greedy step", strconv.Itoa(step)+": "+r.name)
				break
			}
		}
		if changed == nil {
			t.Note("No rule fits " + show(tm) + ": rewriting one step at a time ends here")
			return tm
		}
		strip.Splice(0, strip.Len(), strings.ReplaceAll(show(changed), " ", ""))
		tm = changed
	}
	t.Note("Stopped after " + strconv.Itoa(maxSteps) + " steps with a rule still fitting")
	return tm
}

// -- the e-graph -----------------------------------------------------------------------

// match is a place where a rule fits: the rule, the class it matched, and what its variables stand for.
type match struct {
	rule     int
	cls      int
	bindings map[string]int
}

// graph is e-nodes grouped into e-classes of equal terms.
//
// E-node i has an operator and argument classes. `parent` is a union-find forest over the node numbers: a
// class is named by the smallest node in it, and find(i) gives the class of node i. `memo` maps an
// operator with its argument classes to the node that already stands for it, so the same term is never
// stored twice (hash-consing).
type graph struct {
	t        *algoviz.Tracer
	costs    algoviz.JSON
	maxNodes int
	op       []string
	args     [][]int
	parent   []int
	alive    []bool // false for a node that has become a copy of an earlier one
	shown    []int  // the class each row of the table shows
	memo     map[string]int
	full     bool
	table    *algoviz.Grid
}

func newGraph(costs algoviz.JSON, maxNodes int, t *algoviz.Tracer) *graph {
	return &graph{t: t, costs: costs, maxNodes: maxNodes, memo: map[string]int{},
		table: t.Table("e-nodes", []string{}, []string{"class", "cost"})}
}

func (g *graph) size() int {
	return len(g.op)
}

func (g *graph) find(a int) int {
	for g.parent[a] != a {
		g.parent[a] = g.parent[g.parent[a]]
		a = g.parent[a]
	}
	return a
}

func (g *graph) key(operator string, arguments []int) string {
	classes := []string{}
	for _, a := range arguments {
		classes = append(classes, strconv.Itoa(g.find(a)))
	}
	return operator + "(" + strings.Join(classes, ",") + ")"
}

// add is the class of the term `operator(arguments)`, adding a node for it unless one exists. Returns
// -1 when the graph is full.
func (g *graph) add(operator string, arguments []int) int {
	key := g.key(operator, arguments)
	if node, ok := g.memo[key]; ok {
		return g.find(node)
	}
	if g.size() == g.maxNodes {
		g.full = true
		return -1
	}
	node := g.size()
	classes := []int{}
	names := []string{}
	for _, a := range arguments {
		classes = append(classes, g.find(a))
		names = append(names, "e"+strconv.Itoa(g.find(a)))
	}
	g.op = append(g.op, operator)
	g.args = append(g.args, classes)
	g.parent = append(g.parent, node)
	g.alive = append(g.alive, true)
	g.shown = append(g.shown, node)
	g.memo[key] = node
	label := operator
	if len(names) > 0 {
		label = strings.Join(names, " "+operator+" ")
	}
	g.table.AddRow("e" + strconv.Itoa(node) + ": " + label)
	g.table.Set(node, 0, node)
	return node
}

func (g *graph) addTerm(tm *term) int {
	arguments := []int{}
	for _, kid := range tm.kids {
		arguments = append(arguments, g.addTerm(kid))
	}
	return g.add(tm.op, arguments)
}

// union declares two classes equal. Returns false if they already were.
func (g *graph) union(a, b int) bool {
	a = g.find(a)
	b = g.find(b)
	if a == b {
		return false
	}
	g.parent[max(a, b)] = min(a, b)
	for node := 0; node < g.size(); node++ {
		cls := g.find(node)
		if g.shown[node] != cls {
			g.shown[node] = cls
			g.table.Set(node, 0, cls)
		}
	}
	return true
}

// rebuild restores the invariant after unions: two nodes with the same operator and equal argument
// classes are the same term, so their classes are merged and the later node is retired.
func (g *graph) rebuild() {
	changed := true
	for changed {
		changed = false
		fresh := map[string]int{}
		for node := 0; node < g.size(); node++ {
			if !g.alive[node] {
				continue
			}
			key := g.key(g.op[node], g.args[node])
			first, ok := fresh[key]
			if !ok {
				fresh[key] = node
				continue
			}
			g.alive[node] = false
			g.table.Mark(node, 0, "rejected")
			if g.union(first, node) {
				changed = true
			}
		}
		g.memo = fresh
	}
}

// match is every way the pattern fits some term of the class, as bindings of its variables to classes.
func (g *graph) match(pattern *term, cls int, bound map[string]int) []map[string]int {
	cls = g.find(cls)
	found := []map[string]int{}
	if pattern.isVariable() {
		if b, ok := bound[pattern.op]; ok {
			if g.find(b) == cls {
				found = append(found, bound)
			}
			return found
		}
		extended := maps.Clone(bound)
		extended[pattern.op] = cls
		found = append(found, extended)
		return found
	}
	for node := 0; node < g.size(); node++ {
		if !g.alive[node] || g.find(node) != cls {
			continue
		}
		if g.op[node] != pattern.op || len(g.args[node]) != len(pattern.kids) {
			continue
		}
		partial := []map[string]int{bound}
		for k := 0; k < len(pattern.kids); k++ {
			extended := []map[string]int{}
			for _, bindings := range partial {
				extended = append(extended, g.match(pattern.kids[k], g.args[node][k], bindings)...)
			}
			partial = extended
		}
		found = append(found, partial...)
	}
	return found
}

// instantiate adds the pattern with its variables filled in. Returns its class, or -1 if the graph is
// full.
func (g *graph) instantiate(pattern *term, bound map[string]int) int {
	if pattern.isVariable() {
		return bound[pattern.op]
	}
	arguments := []int{}
	for _, kid := range pattern.kids {
		argument := g.instantiate(kid, bound)
		if argument == -1 {
			return -1
		}
		arguments = append(arguments, argument)
	}
	return g.add(pattern.op, arguments)
}

// saturate applies every rule everywhere it fits, adding the result beside what it matched instead of
// in its place, until a round adds nothing. Returns false if a limit stopped it first.
func (g *graph) saturate(rules []rule, ruleTable *algoviz.Grid, maxIterations int) bool {
	merges := make([]int, len(rules))
	counted := make([]int, len(rules))
	for r := range counted {
		counted[r] = -1
	}
	for iteration := 1; iteration <= maxIterations; iteration++ {
		g.t.Set("iteration", iteration)
		matches := []match{}
		for r := 0; r < len(rules); r++ {
			count := 0
			for cls := 0; cls < g.size(); cls++ {
				if g.find(cls) == cls {
					for _, bindings := range g.match(rules[r].lhs, cls, map[string]int{}) {
						matches = append(matches, match{r, cls, bindings})
						count++
					}
				}
			}
			if count != counted[r] {
				counted[r] = count
				ruleTable.Set(r, 0, count)
			}
		}
		before := g.size()
		merged := false
		for _, found := range matches { // all matches were found before anything is changed
			result := g.instantiate(rules[found.rule].rhs, found.bindings)
			if result == -1 {
				break
			}
			if g.union(found.cls, result) {
				merged = true
				merges[found.rule]++
				ruleTable.Set(found.rule, 1, merges[found.rule])
			}
		}
		g.rebuild()
		g.t.Set("e-nodes", g.size())
		if g.full {
			return false
		}
		if g.size() == before && !merged {
			return true
		}
	}
	return false
}

// extract is the cheapest term of a class. The cost of a node is its operator's cost plus the cost of
// the cheapest term of each argument class; repeat until no class gets cheaper.
func (g *graph) extract(root int) *term {
	best := make([]int, g.size()) // by class: the cost of its cheapest term, and the node at its top
	choice := make([]int, g.size())
	nodeCost := make([]int, g.size())
	for i := range best {
		best[i] = unknown
		choice[i] = -1
		nodeCost[i] = unknown
	}
	changed := true
	for changed {
		changed = false
		for node := 0; node < g.size(); node++ {
			if !g.alive[node] {
				continue
			}
			cost := costOf(g.op[node], g.costs)
			for _, argument := range g.args[node] {
				cost = min(unknown, cost+best[g.find(argument)])
			}
			nodeCost[node] = cost
			cls := g.find(node)
			if cost < best[cls] {
				best[cls] = cost
				choice[cls] = node
				changed = true
			}
		}
	}
	for node := 0; node < g.size(); node++ {
		if g.alive[node] && nodeCost[node] < unknown {
			g.table.Set(node, 1, nodeCost[node])
		}
	}
	return g.build(g.find(root), choice)
}

func (g *graph) build(cls int, choice []int) *term {
	node := choice[cls]
	g.table.Mark(node, 1, "path")
	kids := []*term{}
	for _, argument := range g.args[node] {
		kids = append(kids, g.build(g.find(argument), choice))
	}
	return &term{g.op[node], kids}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Copy of an earlier node")
	t.Legend("path", "In the cheapest term")
	expression := parse(input.Get("expression").Str())
	rules := []rule{}
	ruleLabels := []string{}
	for _, r := range input.Get("rules").Items() {
		parsed := rule{r.Get("name").Str(), parse(r.Get("lhs").Str()), parse(r.Get("rhs").Str())}
		rules = append(rules, parsed)
		ruleLabels = append(ruleLabels, parsed.name+": "+show(parsed.lhs)+" => "+show(parsed.rhs))
	}
	costs := input.Get("costs")
	maxNodes := input.Get("max_nodes").Int()
	if termSize(expression) > maxNodes {
		panic("max_nodes is too small to hold the expression")
	}
	ruleTable := t.Table("rules", ruleLabels, []string{"matches", "merges"})
	t.Set("start cost", termCost(expression, costs))
	stuck := greedy(expression, rules, input.Get("max_greedy_steps").Int(), t)
	t.Set("greedy cost", termCost(stuck, costs))

	g := newGraph(costs, maxNodes, t)
	root := g.addTerm(expression)
	saturated := g.saturate(rules, ruleTable, input.Get("max_iterations").Int())
	if saturated {
		t.Note("A whole round added nothing: the e-graph is saturated with " + strconv.Itoa(g.size()) +
			" e-nodes, and holds every form the rules can reach")
	} else {
		t.Note("Stopped at the limit with " + strconv.Itoa(g.size()) + " e-nodes and rules still adding more: the " +
			"answer is the best form found so far, not the best there is")
	}
	best := g.extract(root)
	t.Set("best", show(best))
	t.Set("best cost", termCost(best, costs))
}
