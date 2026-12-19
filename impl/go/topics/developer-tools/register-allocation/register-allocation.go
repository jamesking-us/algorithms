// Register allocation: work out where each temporary of a piece of straight-line code is live, then
// fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
// interference graph.
package registerallocation

import (
	"cmp"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// registerStates is the mark that stands for each register.
var registerStates = []string{"path", "tree", "pivot"}

// isVariable: temporaries start with a small letter. `return` is a keyword, and a name that ends with a
// bracket, such as `f(`, is a function.
func isVariable(token string) bool {
	return token[0] >= 'a' && token[0] <= 'z' && !strings.HasSuffix(token, "(") && token != "return"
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

func has(set, v int) bool {
	return (set>>v)&1 != 0
}

func count(registers []int, wanted int) int {
	n := 0
	for _, r := range registers {
		if r == wanted {
			n++
		}
	}
	return n
}

func filled(n, value int) []int {
	s := make([]int, n)
	for i := range s {
		s[i] = value
	}
	return s
}

// allocator is straight-line code over temporaries, and k registers to keep them in.
//
// Every temporary is written before it is read. A temporary ends up in a register, or in -1 if it is
// spilled to memory.
type allocator struct {
	t       *algoviz.Tracer
	k       int
	names   []string
	target  []int   // the temporary each statement assigns, or -1
	uses    [][]int // the temporaries each statement reads
	lines   int
	count   int
	liveOut []int // bit v is set when temporary v is needed after the statement
	start   []int // first and last statement that mentions each temporary
	end     []int
	live    *algoviz.Grid
	result  *algoviz.Grid
}

func newAllocator(code algoviz.JSON, registers int, t *algoviz.Tracer) *allocator {
	if registers < 1 || registers > len(registerStates) {
		panic("the number of registers must be from 1 to " + strconv.Itoa(len(registerStates)))
	}
	a := &allocator{t: t, k: registers}
	labels := []string{}
	for _, st := range code.Items() {
		reads := []int{}
		tokens := []string{}
		for _, item := range st.Get("expr").Items() {
			token := item.Str()
			tokens = append(tokens, token)
			if isVariable(token) {
				v := slices.Index(a.names, token)
				if v == -1 {
					panic(token + " is read before it is written")
				}
				if !slices.Contains(reads, v) {
					reads = append(reads, v)
				}
			}
		}
		a.uses = append(a.uses, reads)
		name := ""
		if st.Has("def") {
			name = st.Get("def").Str()
		}
		if name != "" && !slices.Contains(a.names, name) {
			a.names = append(a.names, name)
		}
		if name == "" {
			a.target = append(a.target, -1)
			labels = append(labels, strconv.Itoa(len(labels)+1)+": "+join(tokens))
		} else {
			a.target = append(a.target, slices.Index(a.names, name))
			labels = append(labels, strconv.Itoa(len(labels)+1)+": "+name+" = "+join(tokens))
		}
	}
	a.lines = len(labels)
	a.count = len(a.names)
	a.liveOut = make([]int, a.lines)
	a.start = filled(a.count, -1)
	a.end = filled(a.count, -1)
	names := slices.Clone(a.names)
	if names == nil {
		names = []string{}
	}
	a.live = t.Table("live", labels, names)
	a.result = t.Table("registers", []string{"linear scan", "colouring"}, names)
	return a
}

// liveness walks the code backwards. A temporary is live after a statement if a later statement reads it
// before any statement writes it again.
func (a *allocator) liveness() {
	alive := 0
	for line := a.lines - 1; line >= 0; line-- {
		a.liveOut[line] = alive
		for v := 0; v < a.count; v++ {
			if has(alive, v) {
				a.live.Mark(line, v, "done")
			}
		}
		assigned := a.target[line]
		if assigned != -1 {
			alive &^= 1 << assigned
			a.live.SetText(line, assigned, "def")
		}
		for _, v := range a.uses[line] {
			alive |= 1 << v
			if v == assigned {
				a.live.SetText(line, v, "both")
			} else {
				a.live.SetText(line, v, "use")
			}
		}
	}
}

// intervals finds each temporary's interval: from the first statement that mentions it to the last.
// Linear scan keeps no more than this, so it cannot see a gap in which the value is not needed. Returns
// the number of cells that lie in such a gap.
func (a *allocator) intervals() int {
	for line := 0; line < a.lines; line++ {
		mentioned := slices.Clone(a.uses[line])
		mentioned = append(mentioned, a.target[line])
		for _, v := range mentioned {
			if v != -1 {
				if a.start[v] == -1 {
					a.start[v] = line
				}
				a.end[v] = line
			}
		}
	}
	holes := 0
	for v := 0; v < a.count; v++ {
		for line := a.start[v]; line < a.end[v]; line++ {
			if !has(a.liveOut[line], v) {
				a.live.Mark(line, v, "visited")
				holes++
			}
		}
	}
	return holes
}

// show writes where a temporary lives into the table of results.
func (a *allocator) show(row, v, register int) {
	if register == -1 {
		a.result.SetText(row, v, "mem")
		a.result.Mark(row, v, "target")
	} else {
		a.result.SetText(row, v, "r"+strconv.Itoa(register+1))
		a.result.Mark(row, v, registerStates[register])
	}
}

// linearScan takes the intervals in order of their start. `active` holds the intervals that occupy a
// register now, in order of their end. An interval that starts when every register is taken forces a
// spill: of itself or of the active interval that ends last, whichever ends later.
func (a *allocator) linearScan() []int {
	order := []int{}
	for v := 0; v < a.count; v++ {
		order = append(order, v)
	}
	slices.SortStableFunc(order, func(x, y int) int { return cmp.Compare(a.start[x], a.start[y]) }) // ties stay in order
	register := filled(a.count, -1)
	free := make([]bool, a.k)
	for i := range free {
		free[i] = true
	}
	active := []int{}
	for _, v := range order {
		for len(active) > 0 && a.end[active[0]] <= a.start[v] {
			free[register[active[0]]] = true // its last use is here or earlier: the register is free
			active = slices.Delete(active, 0, 1)
		}
		if len(active) == a.k {
			last := active[len(active)-1]
			if a.end[last] > a.end[v] {
				a.t.Note("No register is free for " + a.names[v] + ": " + a.names[last] +
					" is needed for longer, so it is spilled and " + a.names[v] + " takes its register")
				register[v] = register[last]
				register[last] = -1
				a.show(0, last, -1)
				active = active[:len(active)-1]
			} else {
				a.t.Note("No register is free for " + a.names[v] + ", and no active interval ends later than it does: " +
					a.names[v] + " is spilled")
			}
		} else {
			spare := 0
			for !free[spare] {
				spare++
			}
			register[v] = spare
		}
		if register[v] != -1 {
			free[register[v]] = false
			place := 0
			for place < len(active) && a.end[active[place]] <= a.end[v] {
				place++
			}
			active = slices.Insert(active, place, v)
		}
		a.show(0, v, register[v])
		held := []string{}
		for _, u := range active {
			held = append(held, a.names[u])
		}
		a.t.Set("active", strings.Join(held, " "))
	}
	a.t.Set("active", nil)
	return register
}

// interference is the interference graph: two temporaries are joined when one is assigned while the
// other is live, so they cannot share a register.
func (a *allocator) interference() algoviz.JSON {
	edges := []string{}
	for line := 0; line < a.lines; line++ {
		d := a.target[line]
		for v := 0; v < a.count; v++ {
			if d != -1 && v != d && has(a.liveOut[line], v) {
				edge := "[" + strconv.Itoa(min(d, v)) + ", " + strconv.Itoa(max(d, v)) + "]"
				if !slices.Contains(edges, edge) {
					edges = append(edges, edge)
				}
			}
		}
	}
	nodes := []string{}
	for _, name := range a.names {
		nodes = append(nodes, "{\"label\": \""+name+"\"}")
	}
	return algoviz.MustParseJSON("{\"directed\": false, \"nodes\": [" + strings.Join(nodes, ", ") + "], \"edges\": [" +
		strings.Join(edges, ", ") + "]}")
}

// colour: simplify by removing a temporary with fewer than k neighbours left, since whatever its
// neighbours get, a register will remain for it. If none is left, remove the one with the most
// neighbours and hope. Select: put them back in reverse order, each in the lowest register that none of
// its neighbours has; one that finds none is spilled.
func (a *allocator) colour(graph *algoviz.Graph) []int {
	neighbours := make([][]int, a.count)
	for _, edge := range graph.Edges() {
		neighbours[edge.U] = append(neighbours[edge.U], edge.V)
		neighbours[edge.V] = append(neighbours[edge.V], edge.U)
	}
	degree := make([]int, a.count)
	for v := 0; v < a.count; v++ {
		degree[v] = len(neighbours[v])
		graph.SetValue(v, float64(degree[v]))
	}
	removed := make([]bool, a.count)
	stack := a.t.Stack("stack", "interference")
	for round := 0; round < a.count; round++ {
		pick := -1
		for v := 0; v < a.count; v++ {
			if !removed[v] && degree[v] < a.k {
				pick = v
				break
			}
		}
		if pick == -1 {
			for v := 0; v < a.count; v++ {
				if !removed[v] && (pick == -1 || degree[v] > degree[pick]) {
					pick = v
				}
			}
			graph.MarkNode(pick, "frontier")
			a.t.Note("Every temporary left has as many neighbours as there are registers, or more: " + a.names[pick] +
				" has the most, so it is removed in the hope that a register is left for it")
		}
		removed[pick] = true
		stack.Push(pick)
		graph.MarkNode(pick, "rejected")
		for _, u := range neighbours[pick] {
			if !removed[u] {
				degree[u]--
				graph.SetValue(u, float64(degree[u]))
			}
		}
	}
	register := filled(a.count, -1)
	for !stack.Empty() {
		v := stack.Pop()
		taken := make([]bool, a.k)
		for u := range graph.Neighbors(v) {
			if !removed[u] && register[u] != -1 {
				taken[register[u]] = true
			}
		}
		removed[v] = false
		spare := 0
		for spare < a.k && taken[spare] {
			spare++
		}
		if spare < a.k {
			register[v] = spare
			graph.MarkNode(v, registerStates[spare])
		} else {
			graph.MarkNode(v, "target")
			a.t.Note("No register is left for " + a.names[v] + ": its neighbours hold every one, so it is spilled")
		}
		a.show(1, v, register[v])
	}
	return register
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	k := input.Get("registers").Int()
	t.Legend("done", "Live after this line")
	t.Legend("visited", "In the interval, not live")
	t.Legend("rejected", "Removed from the graph")
	t.Legend("frontier", "May have to be spilled")
	t.Legend("target", "Spilled to memory")
	for r := 0; r < min(k, len(registerStates)); r++ {
		t.Legend(registerStates[r], "In register r"+strconv.Itoa(r+1))
	}
	t.Set("registers", k)
	a := newAllocator(input.Get("code"), k, t)
	a.liveness()
	holes := a.intervals()
	if holes > 0 {
		t.Note("Some intervals have gaps in which the value is not needed. Linear scan keeps the register " +
			"through the gap; the interference graph does not join temporaries across it")
	}
	scan := a.linearScan()
	graph := t.Graph("interference", a.interference())
	coloured := a.colour(graph)
	t.Set("spilled by linear scan", count(scan, -1))
	t.Set("spilled by colouring", count(coloured, -1))
}
