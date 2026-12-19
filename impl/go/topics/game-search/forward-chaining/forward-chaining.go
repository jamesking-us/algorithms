// Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down.
package forwardchaining

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// rules are Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.
//
// Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
// rule, and every rule an arrow to its conclusion.
type rules struct {
	names      []string
	premises   [][]int
	conclusion []int
	facts      []int
	isFact     []bool
	goal       int
}

func newRules(input algoviz.JSON) *rules {
	rs := &rules{}
	for _, symbol := range input.Get("symbols").Items() {
		rs.names = append(rs.names, symbol.Get("label").Str())
	}
	for _, rule := range input.Get("rules").Items() {
		premise := rule.Get("if").Items()
		indices := make([]int, len(premise))
		for i := range indices {
			indices[i] = slices.Index(rs.names, premise[i].Str())
		}
		rs.premises = append(rs.premises, indices)
		rs.conclusion = append(rs.conclusion, slices.Index(rs.names, rule.Get("then").Str()))
	}
	rs.isFact = make([]bool, len(rs.names))
	for _, name := range input.Get("facts").Items() {
		fact := slices.Index(rs.names, name.Str())
		rs.facts = append(rs.facts, fact)
		rs.isFact[fact] = true
	}
	rs.goal = slices.Index(rs.names, input.Get("goal").Str())
	return rs
}

// node returns the graph node of a rule.
func (rs *rules) node(rule int) int {
	return len(rs.names) + rule
}

func number(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

func (rs *rules) drawing(input algoviz.JSON) algoviz.JSON {
	var nodes, edges []string
	for _, s := range input.Get("symbols").Items() {
		nodes = append(nodes, "{\"label\": \""+s.Get("label").Str()+"\", \"x\": "+number(s.Get("x").Float())+
			", \"y\": "+number(s.Get("y").Float())+"}")
	}
	for r, rule := range input.Get("rules").Items() {
		nodes = append(nodes, "{\"label\": \"r"+strconv.Itoa(r+1)+"\", \"x\": "+number(rule.Get("x").Float())+
			", \"y\": "+number(rule.Get("y").Float())+"}")
		for _, p := range rs.premises[r] {
			edges = append(edges, "["+strconv.Itoa(p)+", "+strconv.Itoa(rs.node(r))+"]")
		}
		edges = append(edges, "["+strconv.Itoa(rs.node(r))+", "+strconv.Itoa(rs.conclusion[r])+"]")
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") +
		"], \"edges\": [" + strings.Join(edges, ", ") + "]}")
}

// showProof marks the rules that derived a symbol, all the way down to the facts.
func (rs *rules) showProof(graph *algoviz.Graph, symbol int, used []int) {
	graph.MarkNode(symbol, "path")
	r := used[symbol]
	if r == -1 {
		return // a fact
	}
	graph.MarkEdge(rs.node(r), symbol, "path")
	graph.MarkNode(rs.node(r), "path")
	for _, p := range rs.premises[r] {
		graph.MarkEdge(p, rs.node(r), "path")
		rs.showProof(graph, p, used)
	}
}

// forward fires every rule whose premises are all known, until the goal is derived or nothing new
// follows.
//
// Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
// true but not yet used.
func forward(rs *rules, graph *algoviz.Graph, t *algoviz.Tracer) bool {
	count := make([]int, len(rs.premises))
	for r := range count {
		count[r] = len(rs.premises[r])
	}
	for r := range count {
		graph.SetValue(rs.node(r), float64(count[r]))
	}
	known := make([]bool, len(rs.names))
	used := make([]int, len(rs.names)) // the rule that first derived each symbol
	for i := range used {
		used[i] = -1
	}
	agenda := t.Queue("agenda", "rules")
	for _, fact := range rs.facts {
		agenda.Push(fact)
		graph.MarkNode(fact, "frontier")
	}
	for !agenda.Empty() {
		p := agenda.Pop()
		if p == rs.goal {
			known[p] = true
			t.Note(rs.names[p] + " is on the agenda: the goal follows from the facts")
			rs.showProof(graph, p, used)
			return true
		}
		if known[p] {
			continue
		}
		known[p] = true
		graph.MarkNode(p, "done")
		for ruleNode := range graph.Neighbors(p) {
			r := ruleNode - len(rs.names)
			count[r]--
			graph.SetValue(ruleNode, float64(count[r]))
			if count[r] == 0 {
				// Every premise is known: the rule fires and its conclusion joins the agenda.
				q := rs.conclusion[r]
				graph.MarkNode(ruleNode, "done")
				graph.MarkEdge(ruleNode, q, "done")
				if used[q] == -1 && !rs.isFact[q] {
					used[q] = r
				}
				agenda.Push(q)
				graph.MarkNode(q, "frontier")
			}
		}
	}
	t.Note("The agenda is empty and " + rs.names[rs.goal] + " was never derived: it does not follow")
	return false
}

// backwardChaining works down from the goal: a symbol holds if it is a fact, or if some rule
// concludes it and every premise of that rule holds. A symbol already being proved further up is
// not tried again.
type backwardChaining struct {
	rs    *rules
	graph *algoviz.Graph
	t     *algoviz.Tracer
	known []bool
	open  []bool // symbols on the stack of goals
	goals *algoviz.Stack[int]
	used  []int // the rule that proved each symbol
}

func newBackwardChaining(rs *rules, graph *algoviz.Graph, t *algoviz.Tracer) *backwardChaining {
	b := &backwardChaining{rs: rs, graph: graph, t: t}
	b.known = make([]bool, len(rs.names))
	b.used = make([]int, len(rs.names))
	for i := range b.used {
		b.used[i] = -1
	}
	b.open = make([]bool, len(rs.names))
	b.goals = t.Stack("goals", "rules")
	for _, fact := range rs.facts {
		b.known[fact] = true
		graph.MarkNode(fact, "done")
	}
	return b
}

func (b *backwardChaining) prove(q int) bool {
	rs, graph, t := b.rs, b.graph, b.t
	if b.known[q] {
		return true
	}
	if b.open[q] {
		t.Note(rs.names[q] + " is already being proved further up: going round a loop proves nothing")
		return false
	}
	t.Enter("prove", "goal", rs.names[q])
	b.open[q] = true
	b.goals.Push(q)
	graph.MarkNode(q, "active")
	for r := range rs.premises {
		if rs.conclusion[r] != q {
			continue
		}
		graph.Inspect(rs.node(r), q)
		graph.MarkNode(rs.node(r), "frontier")
		holds := true
		for _, p := range rs.premises[r] {
			if !b.prove(p) {
				holds = false
				break
			}
		}
		if holds {
			b.known[q] = true
			b.used[q] = r
			graph.MarkNode(rs.node(r), "done")
			graph.MarkEdge(rs.node(r), q, "done")
			graph.MarkNode(q, "done")
			break
		}
		graph.MarkNode(rs.node(r), "rejected")
	}
	if !b.known[q] {
		graph.MarkNode(q, "rejected")
	}
	b.goals.Pop()
	b.open[q] = false
	t.Exit()
	return b.known[q]
}

// solve reports whether the goal follows from the facts and rules, by the method the input names.
func solve(input algoviz.JSON, t *algoviz.Tracer) bool {
	rs := newRules(input)
	graph := t.Graph("rules", rs.drawing(input))
	graph.MarkNode(rs.goal, "target")
	if input.Get("method").Str() == "forward" {
		return forward(rs, graph, t)
	}
	backward := newBackwardChaining(rs, graph, t)
	if backward.prove(rs.goal) {
		t.Note(rs.names[rs.goal] + " is proved: the goal follows from the facts")
		rs.showProof(graph, rs.goal, backward.used)
		return true
	}
	t.Note("Every rule for " + rs.names[rs.goal] + " failed: it does not follow")
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input, t)
}
