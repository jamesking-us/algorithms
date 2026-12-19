// Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
// each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
// straight back to the level where the new clause forces a value. With learning switched off it is plain
// chronological backtracking, for comparison.
package cdclsatsolver

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// solver is a formula over variables x1..xn: every clause must have at least one true literal.
//
// A literal is a variable number, negative for "not". The trail lists the literals made true, in
// order; each has a decision level (how many guesses were in force when it was made) and, unless it
// was a guess, a reason: the clause that forced it.
type solver struct {
	t          *algoviz.Tracer
	clauses    [][]int
	names      []string // c1, c2, ... for the formula and L1, L2, ... for learned clauses
	table      *algoviz.Grid
	shown      *algoviz.Stack[string]
	value      []int // +1 true, -1 false, 0 not yet decided
	levelOf    []int
	reason     []int // the clause that forced the variable, -1 for a guess
	trail      []int
	levelStart []int  // the length of the trail when each guess was made
	flipped    []bool // without learning: a level's guess has been tried both ways
	learned    int
	decisions  int
	conflicts  int
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

func newSolver(variables int, clauses [][]int, t *algoviz.Tracer) *solver {
	s := &solver{t: t}
	var columns []string
	for v := 1; v <= variables; v++ {
		columns = append(columns, "x"+strconv.Itoa(v))
	}
	s.table = t.Table("clauses", []string{}, columns)
	s.shown = t.SymbolStack("trail")
	s.value = make([]int, variables+1)
	s.levelOf = make([]int, variables+1)
	s.reason = make([]int, variables+1)
	for i := range s.reason {
		s.reason[i] = -1
	}
	for _, clause := range clauses {
		s.addClause(slices.Clone(clause), "c"+strconv.Itoa(len(s.clauses)+1))
	}
	return s
}

func literalText(literal int) string {
	if literal > 0 {
		return "x" + strconv.Itoa(literal)
	}
	return "¬x" + strconv.Itoa(-literal)
}

func clauseText(clause []int) string {
	if len(clause) == 0 {
		return "the empty clause"
	}
	var text strings.Builder
	for i, literal := range clause {
		if i > 0 {
			text.WriteString(" ∨ ")
		}
		text.WriteString(literalText(literal))
	}
	return text.String()
}

// resolve returns the resolvent of two clauses on a variable that one has plainly and the other
// negated: every other literal of both, each once, the first clause's literals first.
func resolve(clause, reason []int, variable int) []int {
	result := []int{}
	for _, literal := range clause {
		if abs(literal) != variable {
			result = append(result, literal)
		}
	}
	for _, literal := range reason {
		if abs(literal) != variable && !slices.Contains(result, literal) {
			result = append(result, literal)
		}
	}
	return result
}

// addClause appends a clause to the formula and to the table: +1 or -1 where a variable occurs.
func (s *solver) addClause(clause []int, name string) int {
	row := s.table.AddRow(name + ": " + clauseText(clause))
	for _, literal := range clause {
		if literal > 0 {
			s.table.Set(row, abs(literal)-1, 1)
		} else {
			s.table.Set(row, abs(literal)-1, -1)
		}
	}
	s.clauses = append(s.clauses, clause)
	s.names = append(s.names, name)
	return row
}

func (s *solver) level() int {
	return len(s.levelStart)
}

func (s *solver) levelOfLiteral(literal int) int {
	return s.levelOf[abs(literal)]
}

// literalValue is +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
func (s *solver) literalValue(literal int) int {
	v := s.value[abs(literal)]
	if literal > 0 {
		return v
	}
	return -v
}

// assign makes a literal true at the current level: a guess (reason -1), or forced by a clause.
func (s *solver) assign(literal, because int) {
	v := abs(literal)
	if literal > 0 {
		s.value[v] = 1
	} else {
		s.value[v] = -1
	}
	s.levelOf[v] = s.level()
	s.reason[v] = because
	s.trail = append(s.trail, literal)
	why := "guess"
	if because != -1 {
		why = s.names[because]
	}
	s.shown.Push(literalText(literal) + " @" + strconv.Itoa(s.level()) + " " + why)
	for c := range s.clauses {
		if slices.Contains(s.clauses[c], literal) {
			s.table.Mark(c, v-1, "done")
		} else if slices.Contains(s.clauses[c], -literal) {
			s.table.Mark(c, v-1, "visited")
		}
	}
}

// undoTo takes back every assignment made since the trail was `length` long.
func (s *solver) undoTo(length int) {
	for len(s.trail) > length {
		literal := s.trail[len(s.trail)-1]
		s.trail = s.trail[:len(s.trail)-1]
		v := abs(literal)
		s.shown.Pop()
		s.value[v] = 0
		for c := range s.clauses {
			if slices.Contains(s.clauses[c], literal) || slices.Contains(s.clauses[c], -literal) {
				s.table.Mark(c, v-1, "idle")
			}
		}
	}
}

// jumpBack drops every decision level above target.
func (s *solver) jumpBack(target int) {
	if target < s.level() {
		s.undoTo(s.levelStart[target])
		s.levelStart = s.levelStart[:target]
		s.flipped = s.flipped[:target]
	}
	s.t.Set("level", s.level())
}

func (s *solver) satisfied(c int) bool {
	for _, literal := range s.clauses[c] {
		if s.literalValue(literal) > 0 {
			return true
		}
	}
	return false
}

// propagate makes every forced assignment. Returns the number of a clause with every literal
// false, or -1.
func (s *solver) propagate() int {
	changed := true
	for changed {
		changed = false
		for c := range s.clauses {
			if s.satisfied(c) {
				continue
			}
			var left []int
			for _, literal := range s.clauses[c] {
				if s.literalValue(literal) == 0 {
					left = append(left, literal)
				}
			}
			if len(left) == 0 {
				return c
			}
			if len(left) == 1 {
				// A unit clause: its last literal must be true, and the clause is the reason.
				s.assign(left[0], c)
				changed = true
			}
		}
	}
	return -1
}

// decide guesses true for the lowest-numbered undecided variable. False if every clause is already
// satisfied.
func (s *solver) decide() bool {
	open := false
	for c := range s.clauses {
		if !s.satisfied(c) {
			open = true
		}
	}
	if !open {
		return false
	}
	v := 1
	for s.value[v] != 0 {
		v++
	}
	s.levelStart = append(s.levelStart, len(s.trail))
	s.flipped = append(s.flipped, false)
	s.decisions++
	s.t.Set("decisions", s.decisions)
	s.t.Set("level", s.level())
	s.assign(v, -1)
	return true
}

func (s *solver) atCurrentLevel(clause []int) int {
	count := 0
	for _, literal := range clause {
		if s.levelOfLiteral(literal) == s.level() {
			count++
		}
	}
	return count
}

// analyse works back from a conflict to a clause that the formula implies and that rules it out.
//
// Start from the clause with every literal false. While it has more than one literal from the
// current level, resolve it with the reason of the one assigned last. What is left has a single
// literal from the current level: the first unique implication point. At level 0 nothing was
// guessed, so the resolving goes on until no literal is left at all.
func (s *solver) analyse(conflict int) []int {
	t := s.t
	clause := slices.Clone(s.clauses[conflict])
	t.Set("resolvent", clauseText(clause))
	position := len(s.trail) - 1
	keep := 0
	if s.level() > 0 {
		keep = 1
	}
	for s.atCurrentLevel(clause) > keep {
		for !slices.Contains(clause, -s.trail[position]) {
			position--
		}
		v := abs(s.trail[position])
		because := s.reason[v]
		s.table.Mark(because, v-1, "active")
		clause = resolve(clause, s.clauses[because], v)
		t.Note(literalText(s.trail[position]) + " was forced by " + s.names[because] + ": resolving on x" + strconv.Itoa(v) +
			" leaves " + clauseText(clause))
		t.Set("resolvent", clauseText(clause))
		s.table.Mark(because, v-1, "done")
	}
	return clause
}

// learn adds a learned clause, jumps back to the deepest level of its other literals, and makes its
// one literal from the conflict level true: the clause now forces it.
func (s *solver) learn(clause []int) {
	t := s.t
	asserting := 0
	back := 0
	for _, literal := range clause {
		if s.levelOfLiteral(literal) == s.level() {
			asserting = literal
		} else if s.levelOfLiteral(literal) > back {
			back = s.levelOfLiteral(literal)
		}
	}
	s.learned++
	t.Note("Learn L" + strconv.Itoa(s.learned) + ": " + clauseText(clause) + ". Jump back to level " + strconv.Itoa(back) +
		", where it forces " + literalText(asserting))
	s.jumpBack(back)
	row := s.addClause(clause, "L"+strconv.Itoa(s.learned))
	for _, literal := range clause {
		if literal != asserting {
			s.table.Mark(row, abs(literal)-1, "visited")
		}
	}
	t.Set("resolvent", nil)
	s.assign(asserting, row)
}

// backtrack, without learning, returns to the most recent guess not yet tried both ways and flips
// it. False if there is none left.
func (s *solver) backtrack() bool {
	for s.level() > 0 && s.flipped[len(s.flipped)-1] {
		s.jumpBack(s.level() - 1)
	}
	if s.level() == 0 {
		return false
	}
	start := s.levelStart[len(s.levelStart)-1]
	guess := s.trail[start]
	s.t.Note("Take back the latest guess not yet tried both ways, x" + strconv.Itoa(abs(guess)) + ", and try it false")
	s.undoTo(start)
	s.flipped[len(s.flipped)-1] = true
	s.t.Set("level", s.level())
	s.assign(-guess, -1)
	return true
}

// solve propagates, guesses, and on every conflict either learns a clause and jumps back, or
// backtracks.
func (s *solver) solve(learning bool) bool {
	t := s.t
	t.Set("level", 0)
	for {
		conflict := s.propagate()
		if conflict == -1 {
			if !s.decide() {
				return true
			}
			continue
		}
		s.conflicts++
		t.Set("conflicts", s.conflicts)
		for _, literal := range s.clauses[conflict] {
			s.table.Mark(conflict, abs(literal)-1, "target")
		}
		t.Note("Conflict: every literal of " + s.names[conflict] + " is false")
		var clause []int
		if learning {
			clause = s.analyse(conflict)
		}
		for _, literal := range s.clauses[conflict] {
			s.table.Mark(conflict, abs(literal)-1, "visited")
		}
		if !learning {
			if !s.backtrack() {
				return false
			}
		} else if len(clause) == 0 {
			return false
		} else {
			s.learn(clause)
		}
	}
}

func (s *solver) tally() string {
	guesses := strconv.Itoa(s.decisions) + " guesses"
	if s.decisions == 1 {
		guesses = "1 guess"
	}
	clashes := strconv.Itoa(s.conflicts) + " conflicts"
	if s.conflicts == 1 {
		clashes = "1 conflict"
	}
	return guesses + ", " + clashes
}

// satisfiable returns a satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or nil if
// there is none.
func satisfiable(variables int, clauses [][]int, learning bool, t *algoviz.Tracer) []int {
	t.Legend("done", "True")
	t.Legend("visited", "False")
	t.Legend("target", "Conflict")
	t.Legend("active", "Resolved on")
	s := newSolver(variables, clauses, t)
	if s.solve(learning) {
		t.Note("Satisfiable: every clause has a true literal (" + s.tally() + ")")
		return s.value[1:]
	}
	if learning {
		t.Note("Resolving reached the empty clause, which nothing satisfies: unsatisfiable (" + s.tally() + ")")
	} else {
		t.Note("Unsatisfiable: every guess has failed both ways (" + s.tally() + ")")
	}
	return nil
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var clauses [][]int
	for _, clause := range input.Get("clauses").Items() {
		clauses = append(clauses, clause.Ints())
	}
	satisfiable(input.Get("variables").Int(), clauses, input.Get("learning").Bool(), t)
}
