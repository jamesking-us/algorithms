// DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating.
package dpllsatsolver

import (
	"strconv"
	"strings"

	"algoviz"
)

// dpll is a formula over variables x1..xn: every clause must have at least one true literal.
//
// A literal is a variable number, negative for "not". The table has a row for every clause and
// a column for every variable, holding +1 or -1 where the variable occurs.
type dpll struct {
	variables  int
	clauses    [][]int
	t          *algoviz.Tracer
	occurs     [][]int // the clauses each variable is in
	table      *algoviz.Grid
	assignment *algoviz.Grid
	trail      *algoviz.Stack[int]
	value      []int // +1 true, -1 false, 0 not yet decided
	decisions  int
	conflicts  int
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

func newDpll(variables int, clauses [][]int, t *algoviz.Tracer) *dpll {
	d := &dpll{variables: variables, clauses: clauses, t: t}
	var names []string
	for v := 1; v <= variables; v++ {
		names = append(names, "x"+strconv.Itoa(v))
	}
	d.occurs = make([][]int, variables+1)
	var rows, labels strings.Builder
	for c := range clauses {
		signs := make([]string, variables)
		for i := range signs {
			signs[i] = "null"
		}
		for _, literal := range clauses[c] {
			if literal > 0 {
				signs[abs(literal)-1] = "1"
			} else {
				signs[abs(literal)-1] = "-1"
			}
			d.occurs[abs(literal)] = append(d.occurs[abs(literal)], c)
		}
		if c > 0 {
			rows.WriteString(", ")
			labels.WriteString(", ")
		}
		rows.WriteString("[" + strings.Join(signs, ", ") + "]")
		labels.WriteString("\"" + clauseText(clauses[c]) + "\"")
	}
	var columns strings.Builder
	for v := 0; v < variables; v++ {
		if v > 0 {
			columns.WriteString(", ")
		}
		columns.WriteString("\"" + names[v] + "\"")
	}
	d.table = t.Grid("clauses", algoviz.MustParseJSON("{\"values\": ["+rows.String()+"], \"row_labels\": ["+
		labels.String()+"], \"col_labels\": ["+columns.String()+"]}"))
	d.assignment = t.Table("assignment", []string{"value"}, names)
	d.trail = t.Stack("trail")
	d.value = make([]int, variables+1)
	return d
}

func literalText(literal int) string {
	if literal > 0 {
		return "x" + strconv.Itoa(literal)
	}
	return "¬x" + strconv.Itoa(-literal)
}

func clauseText(clause []int) string {
	var parts []string
	for _, literal := range clause {
		parts = append(parts, literalText(literal))
	}
	return strings.Join(parts, " ∨ ")
}

// literalValue is +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
func (d *dpll) literalValue(literal int) int {
	v := d.value[abs(literal)]
	if literal > 0 {
		return v
	}
	return -v
}

// assign makes a literal true: a guess, or forced by the clauses.
func (d *dpll) assign(literal int, decision bool) {
	v := abs(literal)
	if literal > 0 {
		d.value[v] = 1
	} else {
		d.value[v] = -1
	}
	d.trail.Push(literal)
	if literal > 0 {
		d.assignment.Set(0, v-1, 1)
	} else {
		d.assignment.Set(0, v-1, 0)
	}
	if decision {
		d.assignment.Mark(0, v-1, "pivot")
	} else {
		d.assignment.Mark(0, v-1, "path")
	}
	for _, c := range d.occurs[v] {
		if d.literalValue(d.signIn(c, v)) > 0 {
			d.table.Mark(c, v-1, "done")
		} else {
			d.table.Mark(c, v-1, "rejected")
		}
	}
}

// signIn returns the literal of variable v in clause c.
func (d *dpll) signIn(c, v int) int {
	for _, literal := range d.clauses[c] {
		if abs(literal) == v {
			return literal
		}
	}
	return 0
}

// undo takes back every assignment made since the trail was `depth` long.
func (d *dpll) undo(depth int) {
	for d.trail.Len() > depth {
		v := abs(d.trail.Pop())
		d.value[v] = 0
		d.assignment.Clear(0, v-1)
		d.assignment.Mark(0, v-1, "idle")
		for _, c := range d.occurs[v] {
			d.table.Mark(c, v-1, "idle")
		}
	}
}

func (d *dpll) satisfied(c int) bool {
	for _, literal := range d.clauses[c] {
		if d.literalValue(literal) > 0 {
			return true
		}
	}
	return false
}

// openLiterals returns the literals of a clause whose variables are undecided.
func (d *dpll) openLiterals(c int) []int {
	var left []int
	for _, literal := range d.clauses[c] {
		if d.literalValue(literal) == 0 {
			left = append(left, literal)
		}
	}
	return left
}

// propagate makes every forced assignment. Returns false if some clause can no longer be satisfied.
func (d *dpll) propagate() bool {
	t := d.t
	for {
		forced := false
		for c := range d.clauses {
			if d.satisfied(c) {
				continue
			}
			left := d.openLiterals(c)
			if len(left) == 0 {
				d.conflicts++
				t.Set("conflicts", d.conflicts)
				t.Note("Every literal of " + clauseText(d.clauses[c]) + " is false: a conflict")
				return false
			}
			if len(left) == 1 {
				// A unit clause: its last literal must be true.
				literal := left[0]
				d.table.Mark(c, abs(literal)-1, "active")
				t.Note("Only " + literalText(literal) + " is left in " + clauseText(d.clauses[c]) + ": it must be true")
				d.assign(literal, false)
				forced = true
				break
			}
		}
		if forced {
			continue
		}
		// A pure literal: a variable that occurs with only one sign in the clauses still open.
		for v := 1; v <= d.variables; v++ {
			if d.value[v] != 0 {
				continue
			}
			signs := 0 // bit 1: occurs positive, bit 2: occurs negative
			for _, c := range d.occurs[v] {
				if !d.satisfied(c) {
					if d.signIn(c, v) > 0 {
						signs |= 1
					} else {
						signs |= 2
					}
				}
			}
			if signs == 1 || signs == 2 {
				literal := -v
				if signs == 1 {
					literal = v
				}
				t.Note("x" + strconv.Itoa(v) + " occurs only as " + literalText(literal) + " in the open clauses: make it true")
				d.assign(literal, false)
				forced = true
				break
			}
		}
		if !forced {
			return true
		}
	}
}

// solve propagates, then guesses a variable both ways in turn, backtracking from conflicts.
func (d *dpll) solve() bool {
	t := d.t
	if !d.propagate() {
		return false
	}
	undecided := 0
	for c := range d.clauses {
		if !d.satisfied(c) {
			undecided = abs(d.openLiterals(c)[0]) // a variable of the first open clause
			break
		}
	}
	if undecided == 0 {
		return true // every clause is satisfied
	}
	for _, literal := range []int{undecided, -undecided} {
		depth := d.trail.Len()
		d.decisions++
		t.Set("decisions", d.decisions)
		guess := "false"
		if literal > 0 {
			guess = "true"
		}
		t.Note("Guess x" + strconv.Itoa(undecided) + " = " + guess)
		d.assign(literal, true)
		if d.solve() {
			return true
		}
		d.undo(depth)
	}
	return false
}

func tally(decisions, conflicts int) string {
	guesses := strconv.Itoa(decisions) + " guesses"
	if decisions == 1 {
		guesses = "1 guess"
	}
	clashes := strconv.Itoa(conflicts) + " conflicts"
	if conflicts == 1 {
		clashes = "1 conflict"
	}
	return guesses + ", " + clashes
}

// satisfiable returns a satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or nil if
// there is none.
func satisfiable(variables int, clauses [][]int, t *algoviz.Tracer) []int {
	t.Legend("pivot", "Guess")
	t.Legend("path", "Forced")
	t.Legend("done", "True")
	t.Legend("rejected", "False")
	d := newDpll(variables, clauses, t)
	if !d.solve() {
		t.Note("Unsatisfiable: every guess ends in a conflict (" + tally(d.decisions, d.conflicts) + ")")
		return nil
	}
	t.Note("Satisfiable: every clause has a true literal (" + tally(d.decisions, d.conflicts) + ")")
	return d.value[1:]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var clauses [][]int
	for _, clause := range input.Get("clauses").Items() {
		clauses = append(clauses, clause.Ints())
	}
	satisfiable(input.Get("variables").Int(), clauses, t)
}
