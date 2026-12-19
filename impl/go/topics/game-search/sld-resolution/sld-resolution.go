// Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
// each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
// and going back to the most recent untried clause whenever a goal cannot be resolved.
package sldresolution

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// search holds a program, a substitution built up by unification, and the trail that lets it be undone.
//
// An atom is a predicate name followed by its arguments, each a constant or a variable.
type search struct {
	program    [][][]string
	depthLimit int
	stepLimit  int
	t          *algoviz.Tracer
	binding    map[string]string // what each bound variable stands for
	bound      []string          // the variables bound so far, in order, so binding can be undone
	variables  []string
	uses       []int
	clauses    *algoviz.Grid
	pending    *algoviz.Stack[string] // the goals still to prove, the next one on top
	trail      *algoviz.Stack[string]
	found      *algoviz.Grid
	steps      int    // clause heads tried against a goal
	stopped    string // why the search was cut short, if it was
	answers    [][]string
}

func newSearch(program [][][]string, query [][]string, depthLimit, stepLimit int, t *algoviz.Tracer) *search {
	s := &search{program: program, depthLimit: depthLimit, stepLimit: stepLimit, t: t, binding: map[string]string{}}
	for _, atom := range query {
		for k := 1; k < len(atom); k++ {
			if isVariable(atom[k]) && !slices.Contains(s.variables, atom[k]) {
				s.variables = append(s.variables, atom[k])
			}
		}
	}
	s.uses = make([]int, len(program))
	var labels []string
	for k := range program {
		labels = append(labels, strconv.Itoa(k+1)+": "+clauseText(program[k]))
	}
	s.clauses = t.Table("program", labels, []string{"used"})
	s.pending = t.SymbolStack("goals")
	s.trail = t.SymbolStack("bindings")
	columns := s.variables
	if len(columns) == 0 {
		columns = []string{"proved"}
	}
	s.found = t.Table("answers", []string{}, columns)
	return s
}

// isVariable: variables start with a capital letter, as in Prolog; anything else is a constant.
func isVariable(term string) bool {
	return term[0] >= 'A' && term[0] <= 'Z'
}

func atomText(atom []string) string {
	return atom[0] + "(" + strings.Join(atom[1:], ", ") + ")"
}

func atomsText(atoms [][]string, from int) string {
	var parts []string
	for k := from; k < len(atoms); k++ {
		parts = append(parts, atomText(atoms[k]))
	}
	return strings.Join(parts, ", ")
}

func clauseText(clause [][]string) string {
	if len(clause) == 1 {
		return atomText(clause[0]) + "."
	}
	return atomText(clause[0]) + " :- " + atomsText(clause, 1) + "."
}

// walk follows the substitution from a variable to what it stands for now.
func (s *search) walk(term string) string {
	for {
		next, ok := s.binding[term]
		if !ok {
			return term
		}
		term = next
	}
}

// resolved returns an atom with the substitution applied to its arguments.
func (s *search) resolved(atom []string) []string {
	result := make([]string, len(atom))
	result[0] = atom[0]
	for k := 1; k < len(atom); k++ {
		result[k] = s.walk(atom[k])
	}
	return result
}

func (s *search) bind(variable, term string) {
	s.binding[variable] = term
	s.bound = append(s.bound, variable)
	s.trail.Push(variable + " = " + term)
}

// undo forgets every binding made since `length` variables were bound.
func (s *search) undo(length int) {
	for len(s.bound) > length {
		delete(s.binding, s.bound[len(s.bound)-1])
		s.bound = s.bound[:len(s.bound)-1]
		s.trail.Pop()
	}
}

// unify makes a goal and a clause head equal by binding variables, if that is possible.
// Bindings made before a mismatch is found are left for the caller to undo.
func (s *search) unify(goal, head []string) bool {
	if goal[0] != head[0] || len(goal) != len(head) {
		return false
	}
	for k := 1; k < len(goal); k++ {
		a := s.walk(goal[k])
		b := s.walk(head[k])
		if a == b {
			continue
		}
		if isVariable(b) {
			s.bind(b, a)
		} else if isVariable(a) {
			s.bind(a, b)
		} else {
			return false // two different constants
		}
	}
	return true
}

// renamed returns a copy of a clause with variables of its own: X becomes X1 at the first step of a
// derivation, X2 at the second, and so on. No two steps of one derivation share a depth, so none
// share a name.
func renamed(clause [][]string, depth int) [][]string {
	fresh := make([][]string, len(clause))
	for a := range clause {
		fresh[a] = make([]string, len(clause[a]))
		fresh[a][0] = clause[a][0]
		for k := 1; k < len(clause[a]); k++ {
			if isVariable(clause[a][k]) {
				fresh[a][k] = clause[a][k] + strconv.Itoa(depth)
			} else {
				fresh[a][k] = clause[a][k]
			}
		}
	}
	return fresh
}

func (s *search) recordAnswer() {
	t := s.t
	values := make([]string, len(s.variables))
	for k := range values {
		values[k] = s.walk(s.variables[k])
	}
	s.answers = append(s.answers, values)
	row := s.found.AddRow("answer " + strconv.Itoa(len(s.answers)))
	if len(s.variables) == 0 {
		s.found.SetText(row, 0, "yes")
		t.Note("Nothing is left to prove: the query holds. Go back for other proofs")
		return
	}
	var shown strings.Builder
	for k := range values {
		s.found.SetText(row, k, values[k])
		if k > 0 {
			shown.WriteString(", ")
		}
		shown.WriteString(s.variables[k] + " = " + values[k])
	}
	t.Note("Nothing is left to prove: " + shown.String() + ". Go back for more answers")
}

// solve proves the goals in order, depth first, recording an answer each time none are left.
// The stack on screen holds the same goals, the first of them on top.
func (s *search) solve(goals [][]string, depth int) {
	t := s.t
	if len(goals) == 0 {
		s.recordAnswer()
		return
	}
	goal := s.resolved(goals[0])
	s.pending.Pop()
	t.Set("goal", atomText(goal))
	if depth > s.depthLimit {
		s.stopped = "Stopped " + strconv.Itoa(depth) + " goals deep: " + goal[0] +
			" keeps calling itself with nothing new known. Prolog would go on until it ran out of memory"
		return
	}
	for k := range s.program {
		clause := s.program[k]
		if clause[0][0] != goal[0] || len(clause[0]) != len(goal) {
			continue // another predicate: Prolog's index never looks at it
		}
		if s.steps >= s.stepLimit {
			s.stopped = "Stopped after " + strconv.Itoa(s.steps) + " resolution steps"
			return
		}
		s.steps++
		fresh := renamed(clause, depth)
		mark := len(s.bound)
		s.clauses.Get(k, 0)
		if s.unify(goal, fresh[0]) {
			s.uses[k]++
			s.clauses.Set(k, 0, s.uses[k])
			// The goal is replaced by the clause's body, with what is known so far filled in.
			var body [][]string
			for at := 1; at < len(fresh); at++ {
				body = append(body, s.resolved(fresh[at]))
			}
			for at := len(body) - 1; at >= 0; at-- {
				s.pending.Push(atomText(body[at]))
			}
			rest := append(slices.Clone(body), goals[1:]...)
			s.solve(rest, depth+1)
			if s.stopped != "" {
				return
			}
			// Back here for another way to prove the goal: take the body off again.
			for range body {
				s.pending.Pop()
			}
			t.Set("goal", atomText(goal))
		}
		s.undo(mark)
	}
	// No clause is left for this goal: put it back and fail back to the choice made before it.
	t.Note("No clause is left for " + atomText(goal) + ": go back to the choice before it")
	s.pending.Push(atomText(goals[0]))
}

func atoms(list algoviz.JSON) [][]string {
	var result [][]string
	for _, item := range list.Items() {
		result = append(result, item.Strs())
	}
	return result
}

// answer runs a query and returns the finished search: its answers and whether it was cut short.
func answer(input algoviz.JSON, t *algoviz.Tracer) *search {
	query := atoms(input.Get("query"))
	var program [][][]string
	for _, rule := range input.Get("program").Items() {
		program = append(program, atoms(rule))
	}
	s := newSearch(program, query, input.Get("depth_limit").Int(), input.Get("step_limit").Int(), t)
	t.Note("Query: " + atomsText(query, 0) + "?")
	for at := len(query) - 1; at >= 0; at-- {
		s.pending.Push(atomText(query[at]))
	}
	s.solve(query, 1)
	if s.stopped == "" {
		t.Set("goal", nil)
	}
	t.Set("steps", s.steps)
	if s.stopped != "" {
		t.Note(s.stopped)
	} else if len(s.answers) == 0 {
		t.Note("Every clause has been tried and none led to a proof: the answer is no")
	} else {
		count := len(s.answers)
		noun := " answers"
		if count == 1 {
			noun = " answer"
		}
		t.Note("No clause is left to try: " + strconv.Itoa(count) + noun + " in all")
	}
	return s
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	answer(input, t)
}
