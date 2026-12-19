// Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
// ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
// the ranges to prove that an array index stays in bounds.
package abstractinterpretation

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// inf: a bound this large stands for infinity.
const inf = 1_000_000_000

// bound is a bound as text.
func bound(value int) string {
	if value >= inf {
		return "∞"
	}
	if value <= -inf {
		return "-∞"
	}
	return strconv.Itoa(value)
}

func interval(lo, hi int) string {
	return "[" + bound(lo) + ", " + bound(hi) + "]"
}

func clamp(value int) int {
	return max(-inf, min(inf, value))
}

// join is the smallest state that covers both. A state holds lo and hi for each variable in turn.
func join(a, b []int) []int {
	out := make([]int, len(a))
	for k := 0; k < len(a); k += 2 {
		out[k] = min(a[k], b[k])
		out[k+1] = max(a[k+1], b[k+1])
	}
	return out
}

// widen: a bound that has moved since last time is not followed step by step: it jumps to infinity.
func widen(old, now []int) []int {
	out := make([]int, len(old))
	for k := 0; k < len(old); k += 2 {
		if now[k] >= old[k] {
			out[k] = old[k]
		} else {
			out[k] = -inf
		}
		if now[k+1] <= old[k+1] {
			out[k+1] = old[k+1]
		} else {
			out[k+1] = inf
		}
	}
	return out
}

// narrow takes back what widening gave away: an infinite bound is replaced by the recomputed one.
func narrow(old, now []int) []int {
	out := make([]int, len(old))
	for k := 0; k < len(old); k += 2 {
		if old[k] == -inf {
			out[k] = now[k]
		} else {
			out[k] = old[k]
		}
		if old[k+1] == inf {
			out[k+1] = now[k+1]
		} else {
			out[k+1] = old[k+1]
		}
	}
	return out
}

// statement is an assignment `target = tokens`, where the tokens are one operand or
// `operand + operand` or `operand - operand`, or an access a[target] to the array.
type statement struct {
	access bool
	target string
	tokens []string
}

// guard is a condition `variable comparison constant` on an edge.
type guard struct {
	variable   string
	comparison string
	constant   int
}

func atoi(token string) int {
	value, err := strconv.Atoi(token)
	if err != nil {
		panic(err)
	}
	return value
}

// intervalAnalysis is a control-flow graph whose block 0 is the entry, the statements of each block and
// a guard on each edge. into[b] is the state on entry to block b, or nil while no path is known to reach
// it.
type intervalAnalysis struct {
	graph     *algoviz.Graph
	t         *algoviz.Tracer
	n         int
	blocks    [][]statement
	guards    []*guard // nil for an edge that is always taken
	edges     [][2]int
	variables []string
	length    int
	widening  bool
	maxVisits int
	widenAt   []bool // the blocks an edge leads back to: every loop passes through one
	entryRow  []int
	table     *algoviz.Grid
	shown     [][]int
	isShown   [][]bool
	into      [][]int
	visits    int
}

func newIntervalAnalysis(graph *algoviz.Graph, input algoviz.JSON, t *algoviz.Tracer) *intervalAnalysis {
	a := &intervalAnalysis{graph: graph, t: t, n: graph.Size()}
	n := a.n
	a.length = input.Get("length").Int()
	a.widening = input.Get("widening").Bool()
	a.maxVisits = input.Get("max_visits").Int()
	for _, block := range input.Get("blocks").Items() {
		statements := []statement{}
		for _, item := range block.Items() {
			access := !item.Has("def")
			key := "def"
			if access {
				key = "index"
			}
			name := item.Get(key).Str()
			a.remember(name)
			tokens := []string{}
			if !access {
				for _, token := range item.Get("expr").Items() {
					tokens = append(tokens, token.Str())
					if token.Str()[0] >= 'a' && token.Str()[0] <= 'z' {
						a.remember(token.Str())
					}
				}
			}
			statements = append(statements, statement{access, name, tokens})
		}
		a.blocks = append(a.blocks, statements)
	}
	for _, item := range input.Get("guards").Items() {
		if item.Len() == 0 {
			a.guards = append(a.guards, nil)
		} else {
			a.guards = append(a.guards, &guard{item.At(0).Str(), item.At(1).Str(), item.At(2).Int()})
			a.remember(item.At(0).Str())
		}
	}
	a.widenAt = make([]bool, n)
	for _, edge := range graph.Edges() {
		g := a.guards[len(a.edges)]
		a.edges = append(a.edges, [2]int{edge.U, edge.V})
		if edge.U >= edge.V {
			a.widenAt[edge.V] = true
		}
		if g != nil {
			graph.LabelEdge(edge.U, edge.V, g.variable+" "+g.comparison+" "+strconv.Itoa(g.constant))
		}
	}
	a.entryRow = make([]int, n)
	labels := []string{}
	for b := 0; b < n; b++ {
		a.entryRow[b] = len(labels)
		labels = append(labels, graph.Label(b)+" entry")
		for _, st := range a.blocks[b] {
			if st.access {
				labels = append(labels, "a["+st.target+"] = 0")
			} else {
				labels = append(labels, st.target+" = "+strings.Join(st.tokens, " "))
			}
		}
	}
	columns := []string{}
	for _, name := range a.variables {
		columns = append(columns, name+" min")
		columns = append(columns, name+" max")
	}
	a.table = t.Table("ranges", labels, columns)
	a.shown = make([][]int, len(labels))
	a.isShown = make([][]bool, len(labels))
	for r := range a.shown {
		a.shown[r] = make([]int, len(columns))
		a.isShown[r] = make([]bool, len(columns))
	}
	a.into = make([][]int, n)
	return a
}

func (a *intervalAnalysis) remember(name string) {
	if !slices.Contains(a.variables, name) {
		a.variables = append(a.variables, name)
	}
}

// show writes the range of variable v into a row of the table, if it is not there already.
func (a *intervalAnalysis) show(row, v int, state []int) {
	for c := 2 * v; c <= 2*v+1; c++ {
		if !a.isShown[row][c] || a.shown[row][c] != state[c] {
			a.isShown[row][c] = true
			a.shown[row][c] = state[c]
			if -inf < state[c] && state[c] < inf {
				a.table.Set(row, c, state[c])
			} else {
				a.table.SetText(row, c, bound(state[c]))
			}
		}
	}
}

func (a *intervalAnalysis) showEntry(b int) {
	for v := 0; v < len(a.variables); v++ {
		a.show(a.entryRow[b], v, a.into[b])
	}
}

// operand is the range of a variable, or the single value of a constant: lo, then hi.
func (a *intervalAnalysis) operand(token string, state []int) [2]int {
	v := slices.Index(a.variables, token)
	if v >= 0 {
		return [2]int{state[2*v], state[2*v+1]}
	}
	return [2]int{atoi(token), atoi(token)}
}

// evaluate is the range of `operand`, `operand + operand` or `operand - operand`: lo, then hi.
func (a *intervalAnalysis) evaluate(tokens []string, state []int) [2]int {
	first := a.operand(tokens[0], state)
	if len(tokens) == 1 {
		return first
	}
	other := a.operand(tokens[2], state)
	if tokens[1] == "-" {
		other = [2]int{-other[1], -other[0]}
	} else if tokens[1] != "+" {
		panic("unknown operator " + tokens[1])
	}
	lo := -inf
	if first[0] != -inf && other[0] != -inf {
		lo = clamp(first[0] + other[0])
	}
	hi := inf
	if first[1] != inf && other[1] != inf {
		hi = clamp(first[1] + other[1])
	}
	return [2]int{lo, hi}
}

// transfer is the state at the end of block b, given the state at its start.
func (a *intervalAnalysis) transfer(b int, start []int, visible bool) []int {
	state := slices.Clone(start)
	for k := 0; k < len(a.blocks[b]); k++ {
		st := a.blocks[b][k]
		v := slices.Index(a.variables, st.target)
		if !st.access {
			r := a.evaluate(st.tokens, state)
			state[2*v] = r[0]
			state[2*v+1] = r[1]
		}
		if visible {
			a.show(a.entryRow[b]+1+k, v, state)
		}
	}
	return state
}

// refine is the part of a state in which a guard holds, or nil if it holds nowhere in it.
func (a *intervalAnalysis) refine(state []int, g *guard) []int {
	if g == nil {
		return state
	}
	v := slices.Index(a.variables, g.variable)
	lo := state[2*v]
	hi := state[2*v+1]
	switch g.comparison {
	case "<":
		hi = min(hi, g.constant-1)
	case "<=":
		hi = min(hi, g.constant)
	case ">":
		lo = max(lo, g.constant+1)
	case ">=":
		lo = max(lo, g.constant)
	default:
		panic("unknown comparison " + g.comparison)
	}
	if lo > hi {
		return nil
	}
	out := slices.Clone(state)
	out[2*v] = lo
	out[2*v+1] = hi
	return out
}

// analyse pushes states along the edges until none changes. Returns false if that took more than the
// allowed number of block visits, in which case the states are not yet safe to use.
func (a *intervalAnalysis) analyse() bool {
	top := make([]int, 2*len(a.variables)) // nothing is known about any variable on entry
	for v := 0; v < len(a.variables); v++ {
		top[2*v] = -inf
		top[2*v+1] = inf
	}
	a.into[0] = top
	a.showEntry(0)
	worklist := a.t.Queue("worklist", "cfg")
	queued := make([]bool, a.n)
	worklist.Push(0)
	queued[0] = true
	for !worklist.Empty() {
		if a.visits == a.maxVisits {
			return false
		}
		b := worklist.Pop()
		queued[b] = false
		a.visits++
		a.t.Set("block visits", a.visits)
		a.graph.MarkNode(b, "active")
		out := a.transfer(b, a.into[b], true)
		for k := 0; k < len(a.edges); k++ {
			if a.edges[k][0] != b {
				continue
			}
			s := a.edges[k][1]
			arriving := a.refine(out, a.guards[k])
			if arriving == nil {
				continue // the guard cannot hold: nothing flows along this edge
			}
			merged := arriving
			if a.into[s] != nil {
				merged = join(a.into[s], arriving)
			}
			if a.widening && a.widenAt[s] && a.into[s] != nil {
				widened := widen(a.into[s], merged)
				if !slices.Equal(widened, merged) {
					a.t.Note(a.describe(a.into[s], merged) + " at the loop header " + a.graph.Label(s) +
						": widening sends the moving bound to infinity instead of following it")
				}
				merged = widened
			}
			if a.into[s] == nil || !slices.Equal(merged, a.into[s]) {
				a.into[s] = merged
				a.showEntry(s)
				if !queued[s] {
					queued[s] = true
					worklist.Push(s)
				}
			}
		}
		a.graph.MarkNode(b, "visited")
	}
	return true
}

// describe is the first variable whose range differs between two states, in words.
func (a *intervalAnalysis) describe(old, now []int) string {
	for v := 0; v < len(a.variables); v++ {
		if old[2*v] != now[2*v] || old[2*v+1] != now[2*v+1] {
			return a.variables[v] + " grew from " + interval(old[2*v], old[2*v+1]) + " to " +
				interval(now[2*v], now[2*v+1])
		}
	}
	return "nothing changed"
}

// narrowingPass recomputes the entry state of every block once from its predecessors, in block order,
// and lets the result replace infinite bounds. Returns how many blocks improved.
func (a *intervalAnalysis) narrowingPass() int {
	improved := 0
	for b := 1; b < a.n; b++ {
		if a.into[b] == nil {
			continue
		}
		var recomputed []int
		for k := 0; k < len(a.edges); k++ {
			p := a.edges[k][0]
			if a.edges[k][1] == b && a.into[p] != nil {
				arriving := a.refine(a.transfer(p, a.into[p], false), a.guards[k])
				if arriving != nil {
					if recomputed == nil {
						recomputed = arriving
					} else {
						recomputed = join(recomputed, arriving)
					}
				}
			}
		}
		if recomputed == nil {
			continue
		}
		narrowed := narrow(a.into[b], recomputed)
		if !slices.Equal(narrowed, a.into[b]) {
			improved++
			a.graph.MarkNode(b, "active")
			a.into[b] = narrowed
			a.showEntry(b)
			a.graph.MarkNode(b, "visited")
		}
	}
	for b := 0; b < a.n; b++ {
		if a.into[b] != nil {
			a.transfer(b, a.into[b], true)
		}
	}
	return improved
}

// check decides every array access: "safe" if the whole range of the index is inside the array, "alarm"
// if some of it is outside, "unreached" if no path gets to the access.
func (a *intervalAnalysis) check() []string {
	verdicts := []string{}
	for b := 0; b < a.n; b++ {
		var state []int
		if a.into[b] != nil {
			state = slices.Clone(a.into[b])
		}
		for k := 0; k < len(a.blocks[b]); k++ {
			st := a.blocks[b][k]
			row := a.entryRow[b] + 1 + k
			if state == nil {
				if st.access {
					verdicts = append(verdicts, "unreached")
				}
				continue
			}
			v := slices.Index(a.variables, st.target)
			if !st.access {
				r := a.evaluate(st.tokens, state)
				state[2*v] = r[0]
				state[2*v+1] = r[1]
				continue
			}
			safe := state[2*v] >= 0 && state[2*v+1] <= a.length-1
			state2 := "target"
			if safe {
				verdicts = append(verdicts, "safe")
				state2 = "done"
			} else {
				verdicts = append(verdicts, "alarm")
			}
			a.table.Mark(row, 2*v, state2)
			a.table.Mark(row, 2*v+1, state2)
			if !safe {
				a.t.Note("a[" + st.target + "] in " + a.graph.Label(b) + ": " + st.target + " may be anywhere in " +
					interval(state[2*v], state[2*v+1]) + ", and the array has elements 0 to " + strconv.Itoa(a.length-1))
			}
		}
	}
	return verdicts
}

func frequency(items []string, wanted string) int {
	n := 0
	for _, item := range items {
		if item == wanted {
			n++
		}
	}
	return n
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Index proved in bounds")
	t.Legend("target", "Index may be out of bounds")
	t.Set("array length", input.Get("length").Int())
	graph := t.Graph("cfg", input.Get("cfg"))
	analysis := newIntervalAnalysis(graph, input, t)
	if !analysis.analyse() {
		t.Note("Gave up after " + strconv.Itoa(analysis.visits) + " block visits with the ranges still growing: " +
			"nothing is proved. Without widening the analysis needs as many rounds as the loop itself")
		return
	}
	if !analysis.widening {
		verdicts := analysis.check()
		t.Note("The ranges stopped changing after " + strconv.Itoa(analysis.visits) + " block visits, with no " +
			"widening and so nothing to narrow. Accesses proved in bounds: " + strconv.Itoa(frequency(verdicts, "safe")) +
			" of " + strconv.Itoa(len(verdicts)))
		return
	}
	first := analysis.check()
	if slices.Contains(first, "alarm") {
		t.Note("Widening may have thrown away more than it had to: one narrowing pass, then the check again")
	} else {
		t.Note("Every access is proved already. One narrowing pass tightens the infinite bounds all the same")
	}
	analysis.narrowingPass()
	verdicts := analysis.check()
	t.Note("After " + strconv.Itoa(analysis.visits) + " block visits and one narrowing pass: " +
		strconv.Itoa(frequency(verdicts, "safe")) + " of " + strconv.Itoa(len(verdicts)) +
		" accesses proved in bounds, " + strconv.Itoa(frequency(verdicts, "alarm")) + " reported")
}
