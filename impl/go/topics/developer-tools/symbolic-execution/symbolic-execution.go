// Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
// carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
// condition of a path that reaches a failure to get an input that triggers it.
package symbolicexecution

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

func negated(comparison string) string {
	switch comparison {
	case "<":
		return ">="
	case ">=":
		return "<"
	case ">":
		return "<="
	case "<=":
		return ">"
	case "==":
		return "!="
	case "!=":
		return "=="
	default:
		panic("unknown comparison " + comparison)
	}
}

func holds(left int, comparison string, right int) bool {
	switch comparison {
	case "<":
		return left < right
	case "<=":
		return left <= right
	case ">":
		return left > right
	case ">=":
		return left >= right
	case "==":
		return left == right
	case "!=":
		return left != right
	default:
		panic("unknown comparison " + comparison)
	}
}

// statement is one statement of the function, and the row of the table of code it is shown in.
//
// kind is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or "fail".
// An expression is one operand or `operand op operand` with op one of + - *; a condition is
// `operand comparison operand`.
type statement struct {
	kind      string
	row       int
	target    string
	tokens    []string
	then      []*statement
	otherwise []*statement
}

// parse turns the statements of the input into statement values, adding a line of code for each. A line
// starts with one dot for each block it is nested in.
func parse(source algoviz.JSON, depth int, labels *[]string) []*statement {
	indent := strings.Repeat("· ", depth)
	out := []*statement{}
	for _, item := range source.Items() {
		var st *statement
		if item.Has("def") {
			st = &statement{kind: "def", row: len(*labels)}
			st.target = item.Get("def").Str()
			st.tokens = item.Get("expr").Strs()
			*labels = append(*labels, indent+st.target+" = "+strings.Join(st.tokens, " "))
		} else if item.Has("if") {
			st = &statement{kind: "if", row: len(*labels)}
			st.tokens = item.Get("if").Strs()
			*labels = append(*labels, indent+"if "+strings.Join(st.tokens, " ")+":")
			st.then = parse(item.Get("then"), depth+1, labels)
			if item.Has("else") && item.Get("else").Len() > 0 {
				*labels = append(*labels, indent+"else:")
				st.otherwise = parse(item.Get("else"), depth+1, labels)
			}
		} else if item.Has("while") {
			st = &statement{kind: "while", row: len(*labels)}
			st.tokens = item.Get("while").Strs()
			*labels = append(*labels, indent+"while "+strings.Join(st.tokens, " ")+":")
			st.then = parse(item.Get("do"), depth+1, labels)
		} else {
			st = &statement{kind: "fail", row: len(*labels)}
			*labels = append(*labels, indent+"fail()")
		}
		out = append(out, st)
	}
	return out
}

// constraint is `left comparison right`, where each side is a linear expression over the inputs: a
// coefficient for each input and then a constant.
type constraint struct {
	left       []int
	comparison string
	right      []int
}

// outcome is how a path ended, and its condition.
type outcome struct {
	outcome   string
	condition []constraint
}

// frame is the statements still to do in one block of a path, and the index of the next one.
type frame struct {
	statements []*statement
	next       int
}

// explorer is the function, its inputs, and what the exploration has found so far.
//
// A symbolic value is a slice: the coefficient of each input, then a constant. With inputs x and y,
// [2, -1, 3] is 2*x - y + 3 and [0, 0, 7] is the number 7.
type explorer struct {
	t           *algoviz.Tracer
	inputs      []string
	lo          int
	hi          int
	unroll      int
	body        []*statement
	code        *algoviz.Grid
	executed    []int
	tree        *algoviz.Nodes
	condition   *algoviz.Stack[string]
	constraints []constraint
	names       []string // the variables assigned so far on this path, and their values
	values      [][]int
	paths       int
	solverCalls int
	failures    [][]int // an input for each path that reaches fail()
	outcomes    []outcome
	satisfying  int // how many points the last call of solve found
}

func newExplorer(input algoviz.JSON, t *algoviz.Tracer) *explorer {
	e := &explorer{t: t}
	e.inputs = input.Get("inputs").Strs()
	if len(e.inputs) == 0 || len(e.inputs) > 2 {
		panic("one or two inputs")
	}
	e.lo = input.Get("domain").At(0).Int()
	e.hi = input.Get("domain").At(1).Int()
	e.unroll = input.Get("unroll").Int()
	labels := []string{"f(" + strings.Join(e.inputs, ", ") + "):"}
	e.body = parse(input.Get("body"), 0, &labels)
	e.code = t.Table("code", labels, []string{"runs"})
	e.executed = make([]int, len(labels))
	e.tree = t.Nodes("paths", "tree")
	e.condition = t.SymbolStack("path condition")
	return e
}

// -- symbolic values -----------------------------------------------------------

func (e *explorer) constant(value int) []int {
	out := make([]int, len(e.inputs)+1)
	out[len(e.inputs)] = value
	return out
}

func isConstant(value []int) bool {
	for k := 0; k < len(value)-1; k++ {
		if value[k] != 0 {
			return false
		}
	}
	return true
}

func (e *explorer) operand(token string) []int {
	if slices.Contains(e.inputs, token) {
		value := e.constant(0)
		value[slices.Index(e.inputs, token)] = 1
		return value
	}
	if slices.Contains(e.names, token) {
		return e.values[slices.Index(e.names, token)]
	}
	if token[0] >= 'a' && token[0] <= 'z' {
		panic(token + " is read before it is written")
	}
	value, err := strconv.Atoi(token)
	if err != nil {
		panic(err)
	}
	return e.constant(value)
}

// evaluate is the symbolic value of `operand` or `operand op operand`.
func (e *explorer) evaluate(tokens []string) []int {
	left := e.operand(tokens[0])
	if len(tokens) == 1 {
		return left
	}
	right := e.operand(tokens[2])
	out := make([]int, len(left))
	switch tokens[1] {
	case "+":
		for k := 0; k < len(out); k++ {
			out[k] = left[k] + right[k]
		}
	case "-":
		for k := 0; k < len(out); k++ {
			out[k] = left[k] - right[k]
		}
	case "*":
		if !isConstant(left) && !isConstant(right) {
			panic("a product of two unknowns is not linear")
		}
		factor := right[len(right)-1]
		scaled := left
		if isConstant(left) {
			factor = left[len(left)-1]
			scaled = right
		}
		for k := 0; k < len(out); k++ {
			out[k] = factor * scaled[k]
		}
	default:
		panic("unknown operator " + tokens[1])
	}
	return out
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// text is a linear expression as text, such as `x + 3` or `2*x - y`.
func (e *explorer) text(value []int) string {
	var out strings.Builder
	for k := 0; k < len(e.inputs); k++ {
		c := value[k]
		if c == 0 {
			continue
		}
		term := e.inputs[k]
		if abs(c) != 1 {
			term = strconv.Itoa(abs(c)) + "*" + e.inputs[k]
		}
		if out.Len() == 0 {
			if c > 0 {
				out.WriteString(term)
			} else {
				out.WriteString("-" + term)
			}
		} else {
			if c > 0 {
				out.WriteString(" + ")
			} else {
				out.WriteString(" - ")
			}
			out.WriteString(term)
		}
	}
	c := value[len(value)-1]
	if out.Len() == 0 {
		return strconv.Itoa(c)
	}
	if c > 0 {
		out.WriteString(" + " + strconv.Itoa(c))
	} else if c < 0 {
		out.WriteString(" - " + strconv.Itoa(-c))
	}
	return out.String()
}

func (e *explorer) describe(c constraint) string {
	return e.text(c.left) + " " + c.comparison + " " + e.text(c.right)
}

// -- the solver ----------------------------------------------------------------

func (e *explorer) satisfied(point []int) bool {
	for _, c := range e.constraints {
		left := c.left[len(point)]
		right := c.right[len(point)]
		for k := 0; k < len(point); k++ {
			left += c.left[k] * point[k]
			right += c.right[k] * point[k]
		}
		if !holds(left, c.comparison, right) {
			return false
		}
	}
	return true
}

// solve tries every combination of input values in the domain, smallest first. Returns the first one
// that satisfies the whole path condition (or nil) and, if countAll, leaves in `satisfying` how many do.
func (e *explorer) solve(countAll bool) []int {
	e.solverCalls++
	var first []int
	e.satisfying = 0
	point := make([]int, len(e.inputs))
	for i := range point {
		point[i] = e.lo
	}
	for {
		if e.satisfied(point) {
			e.satisfying++
			if first == nil {
				first = slices.Clone(point)
			}
			if !countAll {
				break
			}
		}
		k := len(point) - 1
		for k >= 0 && point[k] == e.hi {
			point[k] = e.lo
			k--
		}
		if k < 0 {
			break
		}
		point[k]++
	}
	return first
}

// -- exploration ---------------------------------------------------------------

// finish: a path has ended at this node of the tree.
func (e *explorer) finish(node *algoviz.Node, result, state string) {
	e.paths++
	e.t.Set("paths", e.paths)
	e.outcomes = append(e.outcomes, outcome{result, slices.Clone(e.constraints)})
	node.Note(result)
	node.Mark(state)
}

// branch adds a constraint to the path condition and a child to the tree. If nothing in the domain
// satisfies the condition any more, the path is dropped and nil is returned.
func (e *explorer) branch(node *algoviz.Node, field, label string, c constraint) *algoviz.Node {
	child := e.tree.Create(0, label)
	node.SetChild(field, child)
	e.constraints = append(e.constraints, c)
	e.condition.Push(e.describe(c))
	model := e.solve(false)
	e.t.Set("solver calls", e.solverCalls)
	if model == nil {
		child.Note("unsat")
		child.Mark("rejected")
		e.leave()
		return nil
	}
	return child
}

// leave backs out of the branch taken last.
func (e *explorer) leave() {
	e.constraints = e.constraints[:len(e.constraints)-1]
	e.condition.Pop()
}

// extended is the frames below the top one, followed by two more.
func extended(below []frame, first, second frame) []frame {
	out := slices.Clone(below)
	out = append(out, first)
	out = append(out, second)
	return out
}

// explore runs the statements still to do on this path. `work` is a stack of frames; `unrolled` counts
// the loop iterations taken so far on this path.
func (e *explorer) explore(work []frame, node *algoviz.Node, unrolled int) {
	for len(work) > 0 {
		statements := work[len(work)-1].statements
		k := work[len(work)-1].next
		if k == len(statements) {
			work = work[:len(work)-1]
			continue
		}
		work[len(work)-1] = frame{statements, k + 1}
		st := statements[k]
		e.executed[st.row]++
		e.code.Set(st.row, 0, e.executed[st.row])
		if st.kind == "def" {
			value := e.evaluate(st.tokens)
			if i := slices.Index(e.names, st.target); i >= 0 {
				e.values[i] = value
			} else {
				e.names = append(e.names, st.target)
				e.values = append(e.values, value)
			}
			e.t.Set(st.target, e.text(value))
			continue
		}
		if st.kind == "fail" {
			model := e.solve(true)
			e.t.Set("solver calls", e.solverCalls)
			e.failures = append(e.failures, model)
			e.finish(node, "BUG", "target")
			total := 1
			found := []string{}
			for i := 0; i < len(e.inputs); i++ {
				total *= e.hi - e.lo + 1
				found = append(found, e.inputs[i]+" = "+strconv.Itoa(model[i]))
			}
			e.t.Note("fail() is reached. Solving the path condition gives " + strings.Join(found, ", ") + "; " +
				strconv.Itoa(e.satisfying) + " of the " + strconv.Itoa(total) + " possible inputs take this path")
			return
		}
		left := e.evaluate([]string{st.tokens[0]})
		right := e.evaluate([]string{st.tokens[2]})
		comparison := st.tokens[1]
		loop := st.kind == "while"
		if isConstant(left) && isConstant(right) {
			// Nothing unknown in the condition: only one way to go, and no fork.
			if holds(left[len(left)-1], comparison, right[len(right)-1]) {
				if loop {
					if unrolled == e.unroll {
						e.finish(node, "cut", "frontier")
						return
					}
					unrolled++
					work[len(work)-1] = frame{statements, k} // after the body, test again
				}
				work = append(work, frame{st.then, 0})
			} else if !loop {
				work = append(work, frame{st.otherwise, 0})
			}
			continue
		}
		namesAtFork := slices.Clone(e.names)
		valuesAtFork := slices.Clone(e.values)
		below := slices.Clone(work[:len(work)-1])
		source := st.tokens[0] + comparison + st.tokens[2]
		child := e.branch(node, "0", source, constraint{left, comparison, right})
		if child != nil {
			if loop && unrolled == e.unroll {
				e.finish(child, "cut", "frontier")
			} else if loop {
				e.explore(extended(below, frame{statements, k}, frame{st.then, 0}), child, unrolled+1)
			} else {
				e.explore(extended(below, frame{statements, k + 1}, frame{st.then, 0}), child, unrolled)
			}
			e.leave()
		}
		for i := 0; i < len(e.names); i++ { // the other branch starts from the values at the fork
			if i >= len(namesAtFork) {
				e.t.Set(e.names[i], nil)
			} else if !slices.Equal(e.values[i], valuesAtFork[i]) {
				e.t.Set(namesAtFork[i], e.text(valuesAtFork[i]))
			}
		}
		e.names = namesAtFork
		e.values = valuesAtFork
		source = st.tokens[0] + negated(comparison) + st.tokens[2]
		child = e.branch(node, "1", source, constraint{left, negated(comparison), right})
		if child != nil {
			e.explore(extended(below, frame{statements, k + 1}, frame{st.otherwise, 0}), child, unrolled)
			e.leave()
		}
		return
	}
	e.finish(node, "ok", "done")
}

func (e *explorer) run() {
	root := e.tree.Create(0, "start")
	e.explore([]frame{{e.body, 0}}, root, 0)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Ends normally")
	t.Legend("target", "Reaches fail()")
	t.Legend("rejected", "No input takes this path")
	t.Legend("frontier", "Cut off: loop limit reached")
	e := newExplorer(input, t)
	e.run()
	cut := 0
	for _, o := range e.outcomes {
		if o.outcome == "cut" {
			cut++
		}
	}
	summary := strconv.Itoa(e.paths) + " paths explored with " + strconv.Itoa(e.solverCalls) + " solver calls; " +
		strconv.Itoa(len(e.failures)) + " reach fail()"
	if cut > 0 {
		summary += "; " + strconv.Itoa(cut) + " cut off after " + strconv.Itoa(e.unroll) +
			" loop iterations, so longer runs were not examined"
	}
	t.Note(summary)
}
