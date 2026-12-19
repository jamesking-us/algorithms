// Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would break it, so the output always parses.
package constraineddecoding

import (
	"strconv"
	"strings"

	"algoviz"
)

const end = "<end>" // the token that stops decoding

// fits tells whether the token belongs to the kind an arrow asks for. A kind is "string", "number" or one exact token.
func fits(kind, token string) bool {
	switch kind {
	case "string":
		return token[0] == '"'
	case "number":
		return token[0] == '-' || ('0' <= token[0] && token[0] <= '9')
	}
	return token == kind
}

type arrow struct {
	target int
	kind   string
}

// machine is a finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start.
type machine struct {
	graph  *algoviz.Graph
	accept int
	arrows [][]arrow // by state
}

func newMachine(graph *algoviz.Graph, kinds []string, accept int) *machine {
	m := &machine{graph: graph, accept: accept, arrows: make([][]arrow, graph.Size())}
	edges := graph.Edges()
	for e := 0; e < len(edges); e++ {
		m.arrows[edges[e].U] = append(m.arrows[edges[e].U], arrow{edges[e].V, kinds[e]})
		graph.LabelEdge(edges[e].U, edges[e].V, kinds[e])
	}
	return m
}

// step is the state reached by reading `token` in `state`, or -1 if no arrow accepts it.
func (m *machine) step(state int, token string) int {
	for _, a := range m.arrows[state] {
		if fits(a.kind, token) {
			return a.target
		}
	}
	return -1
}

// highest is the allowed token with the highest score in this step's row; the earliest of several equal. -1 if none.
func highest(scores *algoviz.Grid, step int, allowed []bool) int {
	best := -1
	for c := 0; c < scores.Cols(); c++ {
		if allowed[c] && (best < 0 || scores.RealValue(step, c) > scores.RealValue(step, best)) {
			best = c
		}
	}
	return best
}

// decodeFreely takes the top-scoring token at every step, whatever it is, until END or the last step.
func decodeFreely(scores *algoviz.Grid, tokens []string, output *algoviz.Stack[string]) []string {
	var chosen []string
	everything := make([]bool, len(tokens))
	for i := range everything {
		everything[i] = true
	}
	for step := 0; step < scores.Rows(); step++ {
		best := highest(scores, step, everything)
		scores.Mark(step, best, "pivot")
		output.Push(tokens[best])
		if tokens[best] == end {
			break
		}
		chosen = append(chosen, tokens[best])
	}
	return chosen
}

// parses runs the machine over finished text: it parses if every token has an arrow and the walk ends in the
// accepting state.
func parses(m *machine, text []string, t *algoviz.Tracer) bool {
	graph := m.graph
	state := 0
	for i := 0; i <= len(text); i++ {
		token := end
		if i < len(text) {
			token = text[i]
		}
		target := m.step(state, token)
		if target < 0 {
			graph.MarkNode(state, "rejected")
			if i < len(text) {
				t.Note("Token " + strconv.Itoa(i+1) + " is " + token + ", which no arrow out of state " + graph.Label(state) +
					" accepts: the text does not parse")
			} else {
				t.Note("The text stops in state " + graph.Label(state) + ", before the format is complete: it does not parse")
			}
			return false
		}
		graph.MarkNode(state, "visited")
		state = target
	}
	if state != m.accept {
		graph.MarkNode(state, "rejected")
		t.Note("The text stops in state " + graph.Label(state) + ", before the format is complete: it does not parse")
		return false
	}
	graph.MarkNode(state, "done")
	return true
}

// decodeConstrained masks, at every step, the tokens the machine has no arrow for, then takes the top-scoring
// token that is left.
//
// Returns the text, or false if the steps ran out before the accepting state was reached.
func decodeConstrained(scores *algoviz.Grid, tokens []string, m *machine, output *algoviz.Stack[string],
	t *algoviz.Tracer) ([]string, bool) {
	graph := m.graph
	var chosen []string
	state := 0
	graph.MarkNode(state, "active")
	for step := 0; step < scores.Rows(); step++ {
		allowed := make([]bool, len(tokens))
		for c := 0; c < len(tokens); c++ {
			allowed[c] = m.step(state, tokens[c]) >= 0
		}
		for c := 0; c < len(tokens); c++ {
			if !allowed[c] {
				scores.Mark(step, c, "rejected")
			}
		}
		best := highest(scores, step, allowed)
		if best < 0 {
			t.Note("No token in the vocabulary fits state " + graph.Label(state) + ": decoding is stuck")
			return nil, false
		}
		scores.Mark(step, best, "path")
		output.Push(tokens[best])
		target := m.step(state, tokens[best])
		graph.MarkEdge(state, target, "path")
		if target != state {
			graph.MarkNode(state, "visited")
		}
		if tokens[best] != end {
			chosen = append(chosen, tokens[best])
		}
		state = target
		if state == m.accept {
			graph.MarkNode(state, "done")
			return chosen, true
		}
		graph.MarkNode(state, "active")
	}
	t.Note("The steps ran out in state " + graph.Label(state) + ": a mask cannot finish a text that is cut short")
	return nil, false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Unconstrained choice")
	t.Legend("rejected", "Not allowed here")
	t.Legend("path", "Constrained choice")
	t.Legend("active", "Current state")
	t.Legend("visited", "State passed")
	t.Legend("done", "Accepted")
	scores := t.Grid("scores", input.Get("scores"))
	tokens := input.Get("scores").Get("col_labels").Strs()
	kinds := input.Get("kinds").Strs()
	m := newMachine(t.Graph("machine", input.Get("machine")), kinds, input.Get("accept").Int())

	text := decodeFreely(scores, tokens, t.SymbolStack("unconstrained output"))
	if parses(m, text, t) {
		t.Note("The unconstrained text " + strings.Join(text, "") + " happens to parse: nothing guaranteed it")
	}

	masked, ok := decodeConstrained(scores, tokens, m, t.SymbolStack("constrained output"), t)
	if ok {
		t.Note("The constrained text " + strings.Join(masked, "") + " parses: every token followed an arrow of the machine")
	}
}
