// Automated program repair by generate and validate: run the tests and record which lines each one
// executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
// small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
// changed program that passes every test.
package automatedprogramrepair

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// The columns of the program table.
const (
	whenCol   = 0
	resultCol = 1
	leftCol   = 2
	opCol     = 3
	rightCol  = 4
)

type test struct {
	args   []int
	expect int
}

// patch is one small change: put `text` in a column of a line.
type patch struct {
	line   int
	column int
	text   string
}

// swaps is the near relatives of an operator: what a slip of the hand might have typed instead.
func swaps(op string) []string {
	switch op {
	case "<":
		return []string{"<=", ">="}
	case "<=":
		return []string{"<", ">"}
	case ">":
		return []string{">=", "<="}
	case ">=":
		return []string{">", "<"}
	case "==":
		return []string{"!="}
	case "!=":
		return []string{"=="}
	case "+":
		return []string{"-"}
	case "-":
		return []string{"+"}
	case "*":
		return []string{"+"}
	default:
		return []string{}
	}
}

// isNumber: constants are written as digits, perhaps with a minus sign; anything else names a variable.
func isNumber(text string) bool {
	return text[0] == '-' || (text[0] >= '0' && text[0] <= '9')
}

func atoi(text string) int {
	value, err := strconv.Atoi(text)
	if err != nil {
		panic(err)
	}
	return value
}

func value(values map[string]int, text string) int {
	if isNumber(text) {
		return atoi(text)
	}
	return values[text]
}

func boolInt(b bool) int {
	if b {
		return 1
	}
	return 0
}

// execute runs the program on one input. Each line is [when, result, left, op, right]: it sets
// `result` to `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and
// a variable that is 0. It returns the last value assigned and, for every line, whether it ran.
func execute(program [][]string, names []string, args []int) (int, []bool) {
	values := map[string]int{}
	for k := 0; k < len(names); k++ {
		values[names[k]] = args[k]
	}
	last := 0
	ran := make([]bool, len(program))
	for at := 0; at < len(program); at++ {
		line := program[at]
		when := line[whenCol]
		if when != "" {
			var skip bool
			if when[0] == '!' {
				skip = value(values, when[1:]) != 0
			} else {
				skip = value(values, when) == 0
			}
			if skip {
				continue
			}
		}
		ran[at] = true
		left := value(values, line[leftCol])
		right := value(values, line[rightCol])
		switch line[opCol] {
		case "+":
			last = left + right
		case "-":
			last = left - right
		case "*":
			last = left * right
		case "<":
			last = boolInt(left < right)
		case "<=":
			last = boolInt(left <= right)
		case ">":
			last = boolInt(left > right)
		case ">=":
			last = boolInt(left >= right)
		case "==":
			last = boolInt(left == right)
		default:
			last = boolInt(left != right)
		}
		values[line[resultCol]] = last
	}
	return last, ran
}

// suspiciousness is the Tarantula score of a line, in percent: the share of the failing tests that run
// it, against that share plus the share of the passing tests that run it. 0 if no failing test runs the
// line.
func suspiciousness(failedHere, failed, passedHere, passed int) int {
	if failedHere == 0 {
		return 0
	}
	if passedHere == 0 {
		return 100
	}
	return 100 * failedHere * passed / (failedHere*passed + passedHere*failed)
}

// patchesAt is every small change to try on one line: the operator replaced by each of its near
// relatives, then each constant moved up and down by one.
func patchesAt(at int, line []string) []patch {
	changes := []patch{}
	for _, other := range swaps(line[opCol]) {
		changes = append(changes, patch{at, opCol, other})
	}
	for _, column := range []int{leftCol, rightCol} {
		if isNumber(line[column]) {
			changes = append(changes, patch{at, column, strconv.Itoa(atoi(line[column]) + 1)})
			changes = append(changes, patch{at, column, strconv.Itoa(atoi(line[column]) - 1)})
		}
	}
	return changes
}

// firstFailure is the number of the first test the program fails, or -1 if it passes them all.
func firstFailure(program [][]string, names []string, tests []test) int {
	for k := 0; k < len(tests); k++ {
		if last, _ := execute(program, names, tests[k].args); last != tests[k].expect {
			return k
		}
	}
	return -1
}

// localise runs every test, records the lines it executes, and scores each line. Returns the scores.
func localise(program [][]string, names []string, tests []test, spectrum *algoviz.Grid) []int {
	failed := 0
	failedHere := make([]int, len(program))
	passedHere := make([]int, len(program))
	for k := 0; k < len(tests); k++ {
		last, ran := execute(program, names, tests[k].args)
		fails := last != tests[k].expect
		if fails {
			failed++
			spectrum.SetText(0, k, "fail")
			spectrum.Mark(0, k, "target")
		} else {
			spectrum.SetText(0, k, "pass")
			spectrum.Mark(0, k, "done")
		}
		for at := 0; at < len(program); at++ {
			if ran[at] {
				spectrum.SetText(at+1, k, "ran")
				if fails {
					failedHere[at]++
				} else {
					passedHere[at]++
				}
			}
		}
	}
	scores := make([]int, len(program))
	for at := 0; at < len(program); at++ {
		scores[at] = suspiciousness(failedHere[at], failed, passedHere[at], len(tests)-failed)
		spectrum.Set(at+1, len(tests), scores[at])
	}
	return scores
}

// bySuspicion is the lines some failing test runs, most suspicious first; equal scores keep the order of
// the program.
func bySuspicion(scores []int) []int {
	order := []int{}
	for at := 0; at < len(scores); at++ {
		if scores[at] > 0 {
			order = append(order, at)
		}
	}
	for i := 1; i < len(order); i++ { // insertion sort: stable, and the list is short
		j := i
		for j > 0 && scores[order[j-1]] < scores[order[j]] {
			order[j], order[j-1] = order[j-1], order[j]
			j--
		}
	}
	return order
}

// repair tries the changes line by line in order of suspicion; validate each by running the tests. The
// first change that passes them all is left in the program and returned; false if none does.
func repair(program [][]string, names []string, tests []test, scores []int, code, spectrum, tried *algoviz.Grid,
	t *algoviz.Tracer) (patch, bool) {
	count := len(tests)
	attempts := 0
	for _, at := range bySuspicion(scores) {
		spectrum.Mark(at+1, count, "pivot")
		for _, p := range patchesAt(at, program[at]) {
			column := p.column
			original := program[at][column]
			program[at][column] = p.text // make the candidate
			code.SetText(at, column, p.text)
			code.Mark(at, column, "pivot")
			attempts++
			row := tried.AddRow(strconv.Itoa(attempts) + ": line " + strconv.Itoa(at+1) + ", " + original + " to " + p.text)
			failed := firstFailure(program, names, tests)
			last := failed
			if failed < 0 {
				last = count - 1
			}
			for k := 0; k <= last; k++ { // a run stops at the first failing test
				if k == failed {
					tried.SetText(row, k, "fail")
				} else {
					tried.SetText(row, k, "pass")
				}
			}
			t.Set("candidates", attempts)
			if failed < 0 {
				tried.SetText(row, count, "keep")
				tried.Mark(row, count, "path")
				code.Mark(at, column, "path")
				return p, true
			}
			tried.SetText(row, count, "drop")
			program[at][column] = original // and put the code back
			code.SetText(at, column, original)
			code.Mark(at, column, "idle")
		}
		spectrum.Mark(at+1, count, "visited")
	}
	return patch{}, false
}

func testLabel(tc test) string {
	var text strings.Builder
	text.WriteString("f(")
	for k := 0; k < len(tc.args); k++ {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString(strconv.Itoa(tc.args[k]))
	}
	text.WriteString(") = " + strconv.Itoa(tc.expect))
	return text.String()
}

func testsOf(list algoviz.JSON) []test {
	tests := []test{}
	for _, item := range list.Items() {
		tests = append(tests, test{item.Get("args").Ints(), item.Get("expect").Int()})
	}
	return tests
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Failing")
	t.Legend("done", "Passing")
	t.Legend("pivot", "Being changed")
	t.Legend("visited", "No fix here")
	t.Legend("path", "Patch")
	rows := input.Get("program").Items()
	program := make([][]string, len(rows))
	given := make([][]string, len(rows))
	for at := 0; at < len(program); at++ {
		program[at] = rows[at].Strs()
		given[at] = slices.Clone(program[at])
	}
	names := input.Get("inputs").Strs()
	tests := testsOf(input.Get("tests"))
	heldOut := testsOf(input.Get("held_out"))
	lines := []string{}
	for at := 0; at < len(program); at++ {
		lines = append(lines, "line "+strconv.Itoa(at+1))
	}
	code := t.Table("program", lines, []string{"when", "result", "left", "op", "right"})
	for at := 0; at < len(program); at++ {
		for column := 0; column < len(program[at]); column++ {
			if program[at][column] != "" {
				code.SetText(at, column, program[at][column])
			}
		}
	}
	labels := []string{}
	for _, tc := range tests {
		labels = append(labels, testLabel(tc))
	}
	spectrumRows := append([]string{"verdict"}, lines...)
	spectrumColumns := slices.Clone(labels)
	spectrumColumns = append(spectrumColumns, "suspicion")
	spectrum := t.Table("spectrum", spectrumRows, spectrumColumns)
	scores := localise(program, names, tests, spectrum)
	if firstFailure(program, names, tests) < 0 {
		t.Note("The program passes all " + strconv.Itoa(len(tests)) + " tests: there is nothing to repair")
		return
	}
	t.Note("Lines that failing tests run and passing tests do not are the most suspicious. " +
		"Try small changes there first")
	patchColumns := slices.Clone(labels)
	patchColumns = append(patchColumns, "verdict")
	tried := t.Table("patches", []string{}, patchColumns)
	p, ok := repair(program, names, tests, scores, code, spectrum, tried, t)
	if !ok {
		t.Note("No single small change passes every test: the fix is outside what this search can try")
		return
	}
	t.Note("Line " + strconv.Itoa(p.line+1) + " with " + given[p.line][p.column] + " changed to " + p.text +
		" passes all " + strconv.Itoa(len(tests)) + " tests")
	for _, tc := range heldOut {
		result, _ := execute(program, names, tc.args)
		if result != tc.expect {
			t.Note("But on a test that was held back, " + testLabel(tc) + ", the patched program gives " +
				strconv.Itoa(result) + ": the patch fits the tests, not the intent")
			return
		}
	}
	if len(heldOut) > 0 {
		count := len(heldOut)
		phrase := " tests that were"
		if count == 1 {
			phrase = " test that was"
		}
		t.Note("It also passes the " + strconv.Itoa(count) + phrase + " held back")
	}
}
