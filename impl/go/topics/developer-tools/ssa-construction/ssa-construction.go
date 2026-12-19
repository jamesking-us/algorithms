// SSA construction: find which block dominates which, place a phi function wherever two definitions of
// a variable can meet, and rename so that every name is assigned exactly once.
package ssaconstruction

import (
	"math/bits"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// isVariable: variables start with a small letter. `if` and `return` are keywords, and a name that ends
// with a bracket, such as `f(`, is a function.
func isVariable(token string) bool {
	return token[0] >= 'a' && token[0] <= 'z' && !strings.HasSuffix(token, "(") &&
		token != "if" && token != "return"
}

// join writes tokens as source text: spaces between them, except inside the brackets of a call.
func join(tokens []string) string {
	var text strings.Builder
	for k := 0; k < len(tokens); k++ {
		if k > 0 && !strings.HasSuffix(tokens[k-1], "(") && tokens[k] != ")" && tokens[k] != "," {
			text.WriteByte(' ')
		}
		text.WriteString(tokens[k])
	}
	return text.String()
}

// statement is an assignment (target is not empty), a branch or a return.
type statement struct {
	target string
	tokens []string
}

// phi is a phi function at the top of a block: one argument for each predecessor of the block.
type phi struct {
	variable  int
	target    string
	arguments []string
	row       int // its row in the table of code
}

func newPhi(variable, arguments int) *phi {
	return &phi{variable: variable, arguments: make([]string, arguments), row: -1}
}

// ssaBuilder is a control-flow graph whose block 0 is the entry, and the statements of each block.
//
// A set of blocks is one integer with bit b set when block b is in it.
type ssaBuilder struct {
	graph        *algoviz.Graph
	t            *algoviz.Tracer
	n            int
	successors   [][]int
	predecessors [][]int
	blocks       [][]statement
	variables    []string // in order of first appearance
	firstRow     []int    // the row of each block's first statement in the table of code
	code         *algoviz.Grid
	dom          []int
	idom         []int
	frontier     []int
	phis         [][]*phi
	renamed      [][]string // the statements of each block in SSA form
	counter      []int
	stack        [][]int
}

func newSsaBuilder(graph *algoviz.Graph, input algoviz.JSON, t *algoviz.Tracer) *ssaBuilder {
	s := &ssaBuilder{graph: graph, t: t, n: graph.Size()}
	n := s.n
	for b := 0; b < n; b++ {
		s.successors = append(s.successors, []int{})
		s.predecessors = append(s.predecessors, []int{})
		s.blocks = append(s.blocks, []statement{})
		s.phis = append(s.phis, []*phi{})
		s.renamed = append(s.renamed, []string{})
	}
	for _, edge := range graph.Edges() {
		s.successors[edge.U] = append(s.successors[edge.U], edge.V)
		s.predecessors[edge.V] = append(s.predecessors[edge.V], edge.U)
	}
	if len(s.predecessors[0]) > 0 {
		panic("the entry block must have no predecessor")
	}
	seen := make([]bool, n)
	seen[0] = true
	reached := 1
	pending := []int{0}
	for len(pending) > 0 {
		u := pending[len(pending)-1]
		pending = pending[:len(pending)-1]
		for _, v := range s.successors[u] {
			if !seen[v] {
				seen[v] = true
				reached++
				pending = append(pending, v)
			}
		}
	}
	if reached < n {
		panic("every block must be reachable from the entry")
	}
	s.firstRow = make([]int, n)
	labels := []string{}
	widest := 1 // the most names one statement reads, or one phi merges
	for b := 0; b < n; b++ {
		s.firstRow[b] = len(labels)
		widest = max(widest, len(s.predecessors[b]))
		for _, item := range input.At(b).Items() {
			target := ""
			if item.Has("def") {
				target = item.Get("def").Str()
			}
			tokens := []string{}
			names := []string{target}
			for _, token := range item.Get("expr").Items() {
				tokens = append(tokens, token.Str())
				if isVariable(token.Str()) {
					names = append(names, token.Str())
				}
			}
			widest = max(widest, len(names)-1)
			for _, name := range names {
				if name != "" && !slices.Contains(s.variables, name) {
					s.variables = append(s.variables, name)
				}
			}
			text := target + " = " + join(tokens)
			if target == "" {
				text = join(tokens)
			}
			labels = append(labels, graph.Label(b)+": "+text)
			s.blocks[b] = append(s.blocks[b], statement{target, tokens})
		}
	}
	columns := []string{"defines"}
	for k := 0; k < widest; k++ {
		columns = append(columns, "arg "+strconv.Itoa(k+1))
	}
	s.code = t.Table("code", labels, columns)
	s.dom = make([]int, n)
	s.idom = make([]int, n)
	for b := range s.idom {
		s.idom[b] = -1
	}
	s.frontier = make([]int, n)
	s.counter = make([]int, len(s.variables))
	for v := 0; v < len(s.variables); v++ {
		s.stack = append(s.stack, []int{0}) // version 0 is the value a variable has on entry
	}
	return s
}

func has(set, b int) bool {
	return (set>>b)&1 != 0
}

// names is the labels of a set of blocks.
func (s *ssaBuilder) names(set int) string {
	labels := []string{}
	for b := 0; b < s.n; b++ {
		if has(set, b) {
			labels = append(labels, s.graph.Label(b))
		}
	}
	return strings.Join(labels, " ")
}

// dominators finds dom[b], the blocks that are on every path from the entry to b. Returns the number of
// passes.
//
// The entry is dominated only by itself. Every other block starts with all blocks and is cut down to
// itself plus what all its predecessors agree on, until a whole pass changes nothing.
func (s *ssaBuilder) dominators() int {
	everything := (1 << s.n) - 1
	for b := 0; b < s.n; b++ {
		if b == 0 {
			s.dom[b] = 1
		} else {
			s.dom[b] = everything
		}
		s.t.Set("dom "+s.graph.Label(b), s.names(s.dom[b]))
	}
	passes := 0
	changed := true
	for changed {
		changed = false
		passes++
		s.t.Set("pass", passes)
		for b := 1; b < s.n; b++ {
			s.graph.MarkNode(b, "active")
			agreed := everything
			for _, p := range s.predecessors[b] {
				s.graph.Inspect(p, b)
				agreed &= s.dom[p]
			}
			agreed |= 1 << b
			if agreed != s.dom[b] {
				s.dom[b] = agreed
				s.t.Set("dom "+s.graph.Label(b), s.names(agreed))
				changed = true
			}
			s.graph.MarkNode(b, "idle")
		}
	}
	s.t.Set("pass", nil)
	return passes
}

// immediateDominators finds idom[b], the closest block that dominates b and is not b. These links form a
// tree with the entry at its root.
//
// The dominators of a block lie on one chain from the entry, so the closest is the one with the most
// dominators of its own.
func (s *ssaBuilder) immediateDominators() {
	for b := 1; b < s.n; b++ {
		best := -1
		for d := 0; d < s.n; d++ {
			if d != b && has(s.dom[b], d) {
				if best == -1 || bits.OnesCount(uint(s.dom[d])) > bits.OnesCount(uint(s.dom[best])) {
					best = d
				}
			}
		}
		s.idom[b] = best
	}
	for b := 0; b < s.n; b++ {
		s.t.Set("dom "+s.graph.Label(b), nil)
	}
	for b := 1; b < s.n; b++ {
		s.t.Set("idom "+s.graph.Label(b), s.graph.Label(s.idom[b]))
	}
}

// frontiers finds frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that
// b dominates, but b does not strictly dominate the block itself.
//
// For each block with several predecessors, climb the idom links from each predecessor and stop at the
// block's own immediate dominator: every block passed has it in its frontier.
func (s *ssaBuilder) frontiers() {
	for b := 0; b < s.n; b++ {
		if len(s.predecessors[b]) < 2 {
			continue
		}
		for _, p := range s.predecessors[b] {
			s.graph.Inspect(p, b)
			runner := p
			for runner != s.idom[b] {
				if !has(s.frontier[runner], b) {
					s.frontier[runner] |= 1 << b
					s.t.Set("DF "+s.graph.Label(runner), s.names(s.frontier[runner]))
				}
				runner = s.idom[runner]
			}
		}
	}
}

// placePhis gives a variable a phi at every block in the dominance frontier of a block that assigns it.
// The phi is itself an assignment, so its block's frontier counts too. Returns the number placed.
func (s *ssaBuilder) placePhis() int {
	placed := 0
	for v := 0; v < len(s.variables); v++ {
		name := s.variables[v]
		work := []int{}
		for b := 0; b < s.n; b++ {
			if slices.ContainsFunc(s.blocks[b], func(st statement) bool { return st.target == name }) {
				work = append(work, b)
			}
		}
		if len(work) == 0 {
			continue
		}
		s.t.Set("variable", name)
		queued := make([]bool, s.n)
		for _, b := range work {
			queued[b] = true
			s.graph.MarkNode(b, "done")
		}
		hasPhi := make([]bool, s.n)
		found := 0
		for len(work) > 0 {
			b := work[0]
			work = work[1:]
			for d := 0; d < s.n; d++ {
				if has(s.frontier[b], d) && !hasPhi[d] {
					hasPhi[d] = true
					p := newPhi(v, len(s.predecessors[d]))
					s.phis[d] = append(s.phis[d], p)
					found++
					s.graph.MarkNode(d, "target")
					p.row = s.code.AddRow(s.graph.Label(d) + ": " + name + " = phi")
					s.code.Mark(p.row, 0, "target")
					s.t.Note("Phi for " + name + " at " + s.graph.Label(d) + ": it is in the dominance frontier of " +
						s.graph.Label(b) + ", which assigns " + name)
					if !queued[d] {
						queued[d] = true
						work = append(work, d)
					}
				}
			}
		}
		if found == 0 {
			s.t.Note("No phi for " + name + ": the blocks that assign it have empty dominance frontiers")
		}
		for b := 0; b < s.n; b++ {
			if queued[b] {
				s.graph.MarkNode(b, "idle")
			}
		}
		placed += found
	}
	s.t.Set("variable", nil)
	return placed
}

// current is the name that variable v goes by at this point of the walk.
func (s *ssaBuilder) current(v int) string {
	return s.variables[v] + strconv.Itoa(s.stack[v][len(s.stack[v])-1])
}

// fresh is a new name for variable v, which is from now on the current one.
func (s *ssaBuilder) fresh(v int) string {
	s.counter[v]++
	s.stack[v] = append(s.stack[v], s.counter[v])
	return s.current(v)
}

// rename renames block b, tells the phis of its successors which name arrives from b, renames the blocks
// b immediately dominates, and then forgets the names b introduced. Called on the entry, this walks the
// whole dominator tree.
func (s *ssaBuilder) rename(b int) {
	s.graph.MarkNode(b, "active")
	pushed := []int{}
	for _, p := range s.phis[b] {
		p.target = s.fresh(p.variable)
		pushed = append(pushed, p.variable)
		s.code.SetText(p.row, 0, p.target)
	}
	for k := 0; k < len(s.blocks[b]); k++ {
		st := s.blocks[b][k]
		row := s.firstRow[b] + k
		tokens := []string{}
		reads := 0
		for _, token := range st.tokens {
			if isVariable(token) {
				name := s.current(slices.Index(s.variables, token))
				tokens = append(tokens, name)
				reads++
				s.code.SetText(row, reads, name)
			} else {
				tokens = append(tokens, token)
			}
		}
		text := join(tokens)
		if st.target != "" {
			v := slices.Index(s.variables, st.target)
			name := s.fresh(v)
			pushed = append(pushed, v)
			s.code.SetText(row, 0, name)
			text = name + " = " + text
		}
		s.renamed[b] = append(s.renamed[b], text)
		s.t.Set("in SSA form", text)
	}
	for _, succ := range s.successors[b] {
		position := slices.Index(s.predecessors[succ], b)
		if len(s.phis[succ]) > 0 {
			s.graph.Inspect(b, succ)
		}
		for _, p := range s.phis[succ] {
			p.arguments[position] = s.current(p.variable)
			s.code.SetText(p.row, 1+position, p.arguments[position])
		}
	}
	for child := 1; child < s.n; child++ {
		if s.idom[child] == b {
			s.rename(child)
		}
	}
	for k := len(pushed) - 1; k >= 0; k-- {
		versions := s.stack[pushed[k]]
		s.stack[pushed[k]] = versions[:len(versions)-1]
	}
	s.graph.MarkNode(b, "visited")
}

// build runs every step. Returns the number of phi functions placed.
func (s *ssaBuilder) build() int {
	s.dominators()
	s.immediateDominators()
	s.frontiers()
	placed := s.placePhis()
	s.rename(0)
	s.t.Set("in SSA form", nil)
	return placed
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Assigns the variable")
	t.Legend("target", "Gets a phi")
	t.Legend("visited", "Renamed")
	t.Legend("active", "Being renamed")
	graph := t.Graph("cfg", input.Get("cfg"))
	builder := newSsaBuilder(graph, input.Get("blocks"), t)
	placed := builder.build()
	if placed == 0 {
		t.Note("No two definitions of a variable ever meet, so no phi was needed: every name is assigned once")
	} else {
		plural := "s"
		if placed == 1 {
			plural = ""
		}
		t.Note(strconv.Itoa(placed) + " phi function" + plural + " placed: every name is now assigned exactly once")
	}
}
