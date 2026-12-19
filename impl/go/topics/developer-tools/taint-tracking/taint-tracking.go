// Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
// calls without running the program, and report every path by which it reaches a call that acts. One
// real run of the program then shows which of the reported flows actually happen.
package tainttracking

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// number is a value of the real run: a number, or nothing (ok false) for text, whose content is not
// modelled.
type number struct {
	v  int
	ok bool
}

// operand is a variable (its column in the table), a number, or a piece of text. variable is -1 for a
// literal; number is not ok for a variable or for text.
type operand struct {
	variable int
	number   number
}

// flow is a flow from a source to a sink: the taint label, and the row of the sink.
type flow struct {
	label int
	row   int
}

// statement is one statement and its row in the table of code.
//
// kind is "def" (target = operand, or target = operand + operand), "call" (a call, with or without a
// target) or "if" (`operand comparison operand`, then, otherwise).
type statement struct {
	kind       string
	row        int
	target     int
	callee     string
	operands   []operand
	comparison string
	then       []*statement
	otherwise  []*statement
}

func newStatement(kind string, row int) *statement {
	return &statement{kind: kind, row: row, target: -1}
}

// function is a helper function: parameters, body and the variable it returns.
type function struct {
	name      string
	params    []int
	locals    []int
	body      []*statement
	result    int
	headerRow int
	returnRow int
}

// program is a main body and helper functions, turned into statements, lines of code and variables.
type program struct {
	sources    []string
	sanitisers []string
	sinks      []string
	labels     []string // the lines of code
	variables  []string // every variable of the main body, then of each function
	scope      []int    // which function each variable belongs to, -1 for the main body
	sourceRows []int    // taint label k comes from the source on sourceRows[k]
	functions  []*function
	body       []*statement
}

func newProgram(input algoviz.JSON) *program {
	p := &program{}
	p.sources = input.Get("sources").Strs()
	p.sanitisers = input.Get("sanitisers").Strs()
	p.sinks = input.Get("sinks").Strs()
	var specs []algoviz.JSON
	if input.Has("functions") {
		specs = input.Get("functions").Items()
	}
	for _, spec := range specs {
		p.functions = append(p.functions, &function{name: spec.Get("name").Str(), result: -1, headerRow: -1,
			returnRow: -1})
	}
	p.body = p.parse(input.Get("body"), -1, 0)
	for k := 0; k < len(specs); k++ {
		spec := specs[k]
		fn := p.functions[k]
		parameters := spec.Get("params").Strs()
		fn.headerRow = len(p.labels)
		p.labels = append(p.labels, "def "+fn.name+"("+strings.Join(parameters, ", ")+"):")
		for _, name := range parameters {
			fn.params = append(fn.params, p.variable(name, k))
		}
		fn.body = p.parse(spec.Get("body"), k, 1)
		fn.result = p.variable(spec.Get("result").Str(), k)
		fn.returnRow = len(p.labels)
		p.labels = append(p.labels, "  return "+spec.Get("result").Str())
		for v := 0; v < len(p.variables); v++ {
			if p.scope[v] == k {
				fn.locals = append(fn.locals, v)
			}
		}
	}
	for row := 0; row < len(p.labels); row++ {
		p.labels[row] = strconv.Itoa(row+1) + ": " + p.labels[row]
	}
	return p
}

// variable is the column of a variable, adding one the first time the name is met in its scope.
func (p *program) variable(name string, inScope int) int {
	for v := 0; v < len(p.variables); v++ {
		if p.variables[v] == name && p.scope[v] == inScope {
			return v
		}
	}
	p.variables = append(p.variables, name)
	p.scope = append(p.scope, inScope)
	return len(p.variables) - 1
}

func (p *program) operand(token string, inScope int) operand {
	first := token[0]
	if first >= 'a' && first <= 'z' {
		return operand{p.variable(token, inScope), number{}}
	}
	if first == '-' || (first >= '0' && first <= '9') {
		value, err := strconv.Atoi(token)
		if err != nil {
			panic(err)
		}
		return operand{-1, number{value, true}}
	}
	return operand{-1, number{}}
}

func (p *program) function(name string) *function {
	for _, fn := range p.functions {
		if fn.name == name {
			return fn
		}
	}
	return nil
}

func (p *program) parse(source algoviz.JSON, inScope, depth int) []*statement {
	indent := strings.Repeat("  ", depth)
	out := []*statement{}
	for _, item := range source.Items() {
		row := len(p.labels)
		var st *statement
		if item.Has("if") {
			st = newStatement("if", row)
			condition := item.Get("if").Strs()
			st.operands = append(st.operands, p.operand(condition[0], inScope))
			st.operands = append(st.operands, p.operand(condition[2], inScope))
			st.comparison = condition[1]
			p.labels = append(p.labels, indent+"if "+strings.Join(condition, " ")+":")
			st.then = p.parse(item.Get("then"), inScope, depth+1)
			if item.Has("else") && item.Get("else").Len() > 0 {
				p.labels = append(p.labels, indent+"else:")
				st.otherwise = p.parse(item.Get("else"), inScope, depth+1)
			}
		} else if item.Has("call") {
			st = newStatement("call", row)
			st.callee = item.Get("call").Str()
			arguments := item.Get("args").Strs()
			for _, token := range arguments {
				st.operands = append(st.operands, p.operand(token, inScope))
			}
			text := st.callee + "(" + strings.Join(arguments, ", ") + ")"
			if item.Has("def") {
				text = item.Get("def").Str() + " = " + text
			}
			if slices.Contains(p.sources, st.callee) {
				p.sourceRows = append(p.sourceRows, row)
			}
			p.labels = append(p.labels, indent+text)
			if item.Has("def") {
				st.target = p.variable(item.Get("def").Str(), inScope)
			}
		} else {
			st = newStatement("def", row)
			tokens := item.Get("expr").Strs()
			for k := 0; k < len(tokens); k += 2 {
				st.operands = append(st.operands, p.operand(tokens[k], inScope))
			}
			p.labels = append(p.labels, indent+item.Get("def").Str()+" = "+strings.Join(tokens, " "))
			st.target = p.variable(item.Get("def").Str(), inScope)
		}
		out = append(out, st)
	}
	return out
}

// staticAnalysis follows taint through the program text. Both arms of every `if` are followed, and what
// either leaves tainted stays tainted after it.
//
// state[v][k] says how taint label k reached variable v: the number of the last step of its route, or -1
// if it has not. A step is a cell of the table, and the step before it.
type staticAnalysis struct {
	program    *program
	table      *algoviz.Grid
	flows      *algoviz.Grid
	t          *algoviz.Tracer
	count      int
	stepRow    []int
	stepColumn []int
	stepBefore []int
	state      [][]int
	found      []flow // the flows reported
	calling    []string
}

func newStaticAnalysis(p *program, table, flows *algoviz.Grid, t *algoviz.Tracer) *staticAnalysis {
	a := &staticAnalysis{program: p, table: table, flows: flows, t: t, count: len(p.sourceRows)}
	a.state = make([][]int, len(p.variables))
	for v := range a.state {
		a.state[v] = a.clean()
	}
	return a
}

func (a *staticAnalysis) clean() []int {
	labels := make([]int, a.count)
	for k := range labels {
		labels[k] = -1
	}
	return labels
}

func (a *staticAnalysis) step(row, column, before int) int {
	a.stepRow = append(a.stepRow, row)
	a.stepColumn = append(a.stepColumn, column)
	a.stepBefore = append(a.stepBefore, before)
	return len(a.stepRow) - 1
}

// show writes which sources taint variable v into its cell on a line.
func (a *staticAnalysis) show(row, v int) {
	numbers := []string{}
	for k := 0; k < a.count; k++ {
		if a.state[v][k] != -1 {
			numbers = append(numbers, strconv.Itoa(k+1))
		}
	}
	if len(numbers) > 0 {
		a.table.SetText(row, v, "S"+strings.Join(numbers, ","))
		a.table.Mark(row, v, "target")
	} else {
		a.table.SetText(row, v, "ok")
		a.table.Mark(row, v, "done")
	}
}

// assign: the target carries every label that some operand carries.
func (a *staticAnalysis) assign(row, target int, operands []operand) {
	merged := a.clean()
	for _, op := range operands {
		if op.variable != -1 {
			for k := 0; k < a.count; k++ {
				if merged[k] == -1 && a.state[op.variable][k] != -1 {
					merged[k] = a.step(row, target, a.state[op.variable][k])
				}
			}
		}
	}
	a.state[target] = merged
	a.show(row, target)
}

// report: a sink is called: each label on an argument is a flow from its source to here.
func (a *staticAnalysis) report(st *statement) {
	for _, op := range st.operands {
		if op.variable == -1 {
			continue
		}
		a.show(st.row, op.variable)
		for k := 0; k < a.count; k++ {
			last := a.state[op.variable][k]
			f := flow{k, st.row}
			if last == -1 || slices.Contains(a.found, f) {
				continue
			}
			a.found = append(a.found, f)
			route := []string{}
			for last != -1 {
				a.table.Mark(a.stepRow[last], a.stepColumn[last], "path")
				route = append(route, strconv.Itoa(a.stepRow[last]+1))
				last = a.stepBefore[last]
			}
			slices.Reverse(route)
			steps := len(route)
			route = append(route, strconv.Itoa(st.row+1))
			row := a.flows.AddRow("S" + strconv.Itoa(k+1) + " to " + st.callee + "(): lines " +
				strings.Join(route, " > "))
			a.flows.Set(row, 0, steps)
			a.t.Note("Flow: what the source on line " + strconv.Itoa(a.program.sourceRows[k]+1) + " returned can reach " +
				st.callee + "() on line " + strconv.Itoa(st.row+1))
		}
	}
}

func (a *staticAnalysis) call(st *statement) {
	row := st.row
	if slices.Contains(a.program.sources, st.callee) {
		if st.target != -1 {
			k := slices.Index(a.program.sourceRows, row)
			a.state[st.target] = a.clean()
			a.state[st.target][k] = a.step(row, st.target, -1)
			a.show(row, st.target)
		}
		return
	}
	if slices.Contains(a.program.sinks, st.callee) {
		a.report(st)
	}
	fn := a.program.function(st.callee)
	if fn != nil {
		if slices.Contains(a.calling, fn.name) {
			panic("recursion is not supported")
		}
		a.calling = append(a.calling, fn.name)
		arriving := [][]int{} // read every argument before any parameter is written
		for _, op := range st.operands {
			if op.variable == -1 {
				arriving = append(arriving, a.clean())
			} else {
				arriving = append(arriving, a.state[op.variable])
			}
		}
		for _, v := range fn.locals {
			a.state[v] = a.clean()
		}
		for p := 0; p < len(fn.params); p++ {
			parameter := fn.params[p]
			labels := a.clean()
			for k := 0; k < a.count; k++ {
				before := arriving[p][k]
				if before == -1 {
					labels[k] = -1
				} else {
					labels[k] = a.step(fn.headerRow, parameter, before)
				}
			}
			a.state[parameter] = labels
			a.show(fn.headerRow, parameter)
		}
		a.block(fn.body)
		a.show(fn.returnRow, fn.result)
		a.calling = a.calling[:len(a.calling)-1]
		if st.target != -1 {
			a.assign(row, st.target, []operand{{fn.result, number{}}})
		}
		return
	}
	if st.target == -1 {
		return
	}
	if slices.Contains(a.program.sanitisers, st.callee) || slices.Contains(a.program.sinks, st.callee) {
		a.state[st.target] = a.clean() // whatever went in, the result is clean
		a.show(row, st.target)
	} else {
		a.assign(row, st.target, st.operands) // an unknown function: assume the worst
	}
}

func (a *staticAnalysis) block(statements []*statement) {
	for _, st := range statements {
		switch st.kind {
		case "def":
			a.assign(st.row, st.target, st.operands)
		case "call":
			a.call(st)
		default:
			before := make([][]int, len(a.state))
			for v := range a.state {
				before[v] = slices.Clone(a.state[v])
			}
			a.block(st.then)
			afterThen := a.state
			a.state = before
			a.block(st.otherwise)
			for v := 0; v < len(a.state); v++ { // tainted after the `if` when tainted at the end of either arm
				for k := 0; k < a.count; k++ {
					if afterThen[v][k] != -1 {
						a.state[v][k] = afterThen[v][k]
					}
				}
			}
		}
	}
}

// realRun executes the program once, with a set of taint labels beside every value.
type realRun struct {
	program  *program
	table    *algoviz.Grid
	ran      int // the column that shows which lines ran
	value    []number
	taint    []int  // bit k is set when label k is on the value
	happened []flow // every tainted sink call
	depth    int
}

func newRealRun(p *program, table *algoviz.Grid) *realRun {
	return &realRun{program: p, table: table, ran: len(p.variables), value: make([]number, len(p.variables)),
		taint: make([]int, len(p.variables))}
}

func (r *realRun) valueOf(op operand) number {
	if op.variable == -1 {
		return op.number
	}
	return r.value[op.variable]
}

func (r *realRun) taintOf(op operand) int {
	if op.variable == -1 {
		return 0
	}
	return r.taint[op.variable]
}

func (r *realRun) compare(st *statement) bool {
	left := r.valueOf(st.operands[0])
	right := r.valueOf(st.operands[1])
	if !left.ok || !right.ok {
		panic("a condition must compare numbers")
	}
	switch st.comparison {
	case "==":
		return left.v == right.v
	case "!=":
		return left.v != right.v
	case "<":
		return left.v < right.v
	case ">":
		return left.v > right.v
	default:
		panic("unknown comparison " + st.comparison)
	}
}

func (r *realRun) block(statements []*statement) {
	for _, st := range statements {
		r.table.SetText(st.row, r.ran, "✓")
		if st.kind == "if" {
			if r.compare(st) {
				r.block(st.then)
			} else {
				r.block(st.otherwise)
			}
			continue
		}
		var result number
		labels := 0
		for k := 0; k < len(st.operands); k++ {
			num := r.valueOf(st.operands[k])
			labels |= r.taintOf(st.operands[k])
			if st.kind == "def" { // a sum of numbers is a number; anything else is text
				if k == 0 {
					result = num
				} else if !result.ok || !num.ok {
					result = number{}
				} else {
					result = number{result.v + num.v, true}
				}
			}
		}
		if st.kind == "call" {
			fn := r.program.function(st.callee)
			if slices.Contains(r.program.sources, st.callee) {
				labels = 1 << slices.Index(r.program.sourceRows, st.row)
			} else if slices.Contains(r.program.sinks, st.callee) {
				for k := 0; k < len(r.program.sourceRows); k++ {
					f := flow{k, st.row}
					if (labels>>k)&1 != 0 && !slices.Contains(r.happened, f) {
						r.happened = append(r.happened, f)
					}
				}
				labels = 0
			} else if slices.Contains(r.program.sanitisers, st.callee) {
				labels = 0
			} else if fn != nil {
				r.depth++
				if r.depth > 20 {
					panic("recursion is not supported")
				}
				values := []number{}
				taints := []int{}
				for _, op := range st.operands {
					values = append(values, r.valueOf(op))
					taints = append(taints, r.taintOf(op))
				}
				for p := 0; p < len(fn.params); p++ {
					r.value[fn.params[p]] = values[p]
					r.taint[fn.params[p]] = taints[p]
				}
				r.table.SetText(fn.headerRow, r.ran, "✓")
				r.block(fn.body)
				r.table.SetText(fn.returnRow, r.ran, "✓")
				result = r.value[fn.result]
				labels = r.taint[fn.result]
				r.depth--
			}
		}
		if st.target != -1 {
			r.value[st.target] = result
			r.taint[st.target] = labels
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Tainted")
	t.Legend("done", "Clean")
	t.Legend("path", "On a reported flow")
	t.Legend("visited", "Did not happen in the run")
	p := newProgram(input)
	columns := slices.Clone(p.variables)
	columns = append(columns, "ran")
	table := t.Table("code", p.labels, columns)
	flows := t.Table("flows", []string{}, []string{"steps", "in the run"})
	analysis := newStaticAnalysis(p, table, flows, t)
	analysis.block(p.body)
	if len(analysis.found) == 0 {
		t.Note("No tainted value reaches a sink on any path through the program")
	}
	t.Note("Now one real run of the program, to see which lines execute and what the sinks really receive")
	run := newRealRun(p, table)
	run.block(p.body)
	confirmed := 0
	for k := 0; k < len(analysis.found); k++ {
		if slices.Contains(run.happened, analysis.found[k]) {
			confirmed++
			flows.SetText(k, 1, "yes")
			flows.Mark(k, 1, "target")
		} else {
			flows.SetText(k, 1, "no")
			flows.Mark(k, 1, "visited")
		}
	}
	t.Set("flows reported", len(analysis.found))
	t.Set("flows in the run", confirmed)
	if confirmed < len(analysis.found) {
		t.Note("A reported flow did not happen: the analysis follows both arms of every branch, whatever the " +
			"condition says. It may raise a false alarm, but it does not miss a flow")
	}
}
