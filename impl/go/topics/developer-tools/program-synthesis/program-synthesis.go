// Program synthesis by example: find an expression that maps every example input to its wanted output
// by enumerating expressions from the smallest up. Each new expression is built from two already kept
// and is judged by its outputs on the examples; one that behaves like an expression already kept is
// dropped, so that only one representative of each behaviour is ever built upon.
package programsynthesis

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// expression is an input, a constant, or an operator applied to two smaller expressions of the bank.
type expression struct {
	text     string
	size     int   // the number of inputs, constants and operators in it
	values   []int // its output on each example: its behaviour
	op       string
	left     int // positions in the bank
	right    int
	argument int // which input it is, if it is one
	constant int
	row      int // its row in the table, if it is shown
}

func newExpression() *expression {
	return &expression{size: 1, left: -1, right: -1, argument: -1, row: -1}
}

type example struct {
	args []int
	want int
}

type synthesis struct {
	t             *algoviz.Tracer
	names         []string
	constants     []int
	operators     []string
	examples      []example
	wanted        []int
	prune         bool
	detailSize    int
	maxCandidates int
	capped        bool
	bank          []*expression
	sized         [][]int // sized[s] lists the bank positions of the expressions of size s
	tried         int
	table         *algoviz.Grid
	sizes         *algoviz.Grid
}

func newSynthesis(input algoviz.JSON, t *algoviz.Tracer) *synthesis {
	s := &synthesis{t: t}
	s.names = input.Get("inputs").Strs()
	s.constants = input.Get("constants").Ints()
	s.operators = input.Get("operators").Strs()
	s.examples = examplesOf(input.Get("examples"))
	s.wanted = make([]int, len(s.examples))
	labels := []string{}
	for k := 0; k < len(s.wanted); k++ {
		s.wanted[k] = s.examples[k].want
		labels = append(labels, s.label(s.examples[k].args))
	}
	s.prune = input.Get("prune").Bool()
	s.detailSize = input.Get("detail_size").Int()
	s.maxCandidates = input.Get("max_candidates").Int()
	s.table = t.Table("bank", []string{}, labels)
	s.sizes = t.Table("sizes", []string{}, []string{"tried", "kept"})
	row := s.table.AddRow("wanted")
	for k := 0; k < len(s.wanted); k++ {
		s.table.Set(row, k, s.wanted[k])
		s.table.Mark(row, k, "target")
	}
	return s
}

func examplesOf(list algoviz.JSON) []example {
	examples := []example{}
	for _, item := range list.Items() {
		examples = append(examples, example{item.Get("args").Ints(), item.Get("want").Int()})
	}
	return examples
}

func apply(op string, a, b int) int {
	switch op {
	case "+":
		return a + b
	case "-":
		return a - b
	case "*":
		return a * b
	case "max":
		if a > b {
			return a
		}
		return b
	default:
		panic("unknown operator: " + op)
	}
}

func (s *synthesis) label(args []int) string {
	var text strings.Builder
	for k := 0; k < len(s.names); k++ {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString(s.names[k] + "=" + strconv.Itoa(args[k]))
	}
	return text.String()
}

func bracketed(e *expression) string {
	if e.size == 1 || e.op == "max" {
		return e.text
	}
	return "(" + e.text + ")"
}

func (s *synthesis) combine(op string, left, right int) *expression {
	a := s.bank[left]
	b := s.bank[right]
	e := newExpression()
	e.values = make([]int, len(s.examples))
	for k := 0; k < len(e.values); k++ {
		e.values[k] = apply(op, a.values[k], b.values[k])
	}
	if op == "max" {
		e.text = "max(" + a.text + ", " + b.text + ")"
	} else {
		e.text = bracketed(a) + " " + op + " " + bracketed(b)
	}
	e.size = a.size + b.size + 1
	e.op = op
	e.left = left
	e.right = right
	return e
}

// twin is the position of a kept expression with exactly these outputs, or -1.
func (s *synthesis) twin(values []int) int {
	for position := 0; position < len(s.bank); position++ {
		if slices.Equal(s.bank[position].values, values) {
			return position
		}
	}
	return -1
}

// show gives an expression a row in the table: its output on each example.
func (s *synthesis) show(e *expression) {
	e.row = s.table.AddRow(e.text)
	for k := 0; k < len(e.values); k++ {
		s.table.Set(e.row, k, e.values[k])
		if e.values[k] == s.wanted[k] {
			s.table.Mark(e.row, k, "done")
		}
	}
}

// consider judges one candidate by its behaviour: drop it if a kept expression already behaves the same,
// otherwise keep it. Returns whether it is the program wanted.
func (s *synthesis) consider(e *expression, detailed bool) bool {
	s.tried++
	same := -1
	if s.prune {
		same = s.twin(e.values)
	}
	if same != -1 {
		if detailed {
			s.t.Set("candidate", e.text+" behaves like "+s.bank[same].text+": dropped")
			if s.bank[same].row != -1 {
				s.table.Get(s.bank[same].row, 0)
			}
		}
		return false
	}
	s.bank = append(s.bank, e)
	s.sized[e.size] = append(s.sized[e.size], len(s.bank)-1)
	if detailed {
		s.t.Set("candidate", e.text+": kept")
		s.show(e)
	}
	return slices.Equal(e.values, s.wanted)
}

// grow builds and judges every candidate of one size, in a fixed order, stopping at the program wanted
// (returns true) or at the limit on candidates (sets capped).
func (s *synthesis) grow(size int, detailed bool) bool {
	if size == 1 {
		for k := 0; k < len(s.names); k++ {
			e := newExpression()
			e.text = s.names[k]
			e.values = make([]int, len(s.examples))
			for i := 0; i < len(e.values); i++ {
				e.values[i] = s.examples[i].args[k]
			}
			e.argument = k
			if s.consider(e, detailed) {
				return true
			}
		}
		for _, constant := range s.constants {
			e := newExpression()
			e.text = strconv.Itoa(constant)
			e.values = make([]int, len(s.examples))
			for i := range e.values {
				e.values[i] = constant
			}
			e.constant = constant
			if s.consider(e, detailed) {
				return true
			}
		}
		return false
	}
	for leftSize := 1; leftSize < size-1; leftSize += 2 { // the sizes of the two parts add up to one less
		for _, left := range s.sized[leftSize] {
			for _, right := range s.sized[size-1-leftSize] {
				for _, op := range s.operators {
					if s.tried == s.maxCandidates {
						s.capped = true
						return false
					}
					if s.consider(s.combine(op, left, right), detailed) {
						return true
					}
				}
			}
		}
	}
	return false
}

// search grows expressions by size until one produces every wanted output. Returns its position in the
// bank, or -1 if the size limit or the limit on candidates is reached first.
func (s *synthesis) search(maxSize int) int {
	for size := 0; size <= maxSize; size++ {
		s.sized = append(s.sized, []int{})
	}
	for size := 1; size <= maxSize; size += 2 { // a binary operator joins two odd sizes into an odd size
		row := s.sizes.AddRow("size " + strconv.Itoa(size))
		triedBefore := s.tried
		keptBefore := len(s.bank)
		found := s.grow(size, size <= s.detailSize)
		s.sizes.Set(row, 0, s.tried-triedBefore)
		s.sizes.Set(row, 1, len(s.bank)-keptBefore)
		s.t.Set("tried", s.tried)
		s.t.Set("kept", len(s.bank))
		if found {
			return len(s.bank) - 1
		}
		if s.capped {
			s.t.Note("Stopped at the limit of " + strconv.Itoa(s.tried) + " candidates, part of the way through size " +
				strconv.Itoa(size))
			return -1
		}
		if size == s.detailSize && size < maxSize {
			s.t.Note("Larger sizes are built the same way: from here on only their counts are shown")
		}
	}
	s.t.Note("No expression of size " + strconv.Itoa(maxSize) + " or less fits the examples")
	return -1
}

// value runs a kept expression on inputs it was not built from.
func (s *synthesis) value(position int, args []int) int {
	e := s.bank[position]
	if e.argument != -1 {
		return args[e.argument]
	}
	if e.op == "" {
		return e.constant
	}
	return apply(e.op, s.value(e.left, args), s.value(e.right, args))
}

// synthesise searches for a program, then runs it on the held-out examples. Returns the bank position
// found, or -1.
func synthesise(input algoviz.JSON, t *algoviz.Tracer) int {
	t.Legend("target", "Wanted")
	t.Legend("done", "Matches")
	t.Legend("path", "Found")
	t.Legend("frontier", "Wrong")
	s := newSynthesis(input, t)
	heldOut := examplesOf(input.Get("held_out"))
	labels := []string{}
	for _, ex := range s.examples {
		labels = append(labels, s.label(ex.args))
	}
	for _, ex := range heldOut {
		labels = append(labels, "held out: "+s.label(ex.args))
	}
	check := t.Table("examples", labels, []string{"want", "got"})
	all := slices.Clone(s.examples)
	all = append(all, heldOut...)
	for k := 0; k < len(all); k++ {
		check.Set(k, 0, all[k].want)
	}
	found := s.search(input.Get("max_size").Int())
	t.Set("candidate", nil)
	if found == -1 {
		return found
	}
	program := s.bank[found]
	if program.row == -1 {
		s.show(program)
	}
	for k := 0; k < len(s.examples); k++ {
		s.table.Mark(program.row, k, "path")
	}
	t.Note(program.text + " gives the wanted output on every example, and nothing smaller does")
	wrong := 0
	for k := 0; k < len(all); k++ {
		got := s.value(found, all[k].args)
		check.Set(k, 1, got)
		if got == all[k].want {
			check.Mark(k, 1, "done")
		} else {
			check.Mark(k, 1, "frontier")
		}
		if got != all[k].want {
			wrong++
		}
	}
	if wrong > 0 {
		t.Note("But it is wrong on " + strconv.Itoa(wrong) + " of the " + strconv.Itoa(len(heldOut)) +
			" held-out examples: it fits what it was shown, and that was not enough to pin the intended program down")
	} else if len(heldOut) > 0 {
		t.Note("It is right on the " + strconv.Itoa(len(heldOut)) + " held-out examples as well")
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	synthesise(input, t)
}
