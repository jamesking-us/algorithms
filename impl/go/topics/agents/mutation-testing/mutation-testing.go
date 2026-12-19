// Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
// tests notice. Each mutant is the function with one small change: one operator swapped or one constant
// moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
// share of mutants killed is the mutation score.
package mutationtesting

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	resultCol = 0 // the columns of the program table
	leftCol   = 1
	opCol     = 2
	rightCol  = 3
	elseCol   = 4
)

// test is one test: the arguments and the value the function should return.
type test struct {
	args   []int
	expect int
}

// change is one change to try: put the text in this line and column.
type change struct {
	line   int
	column int
	text   string
}

// swaps is the near relatives each operator is swapped for.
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
		return nil
	}
}

// isNumber: constants are written as digits, perhaps with a minus sign; anything else names a variable.
func isNumber(text string) bool {
	return text[0] == '-' || (text[0] >= '0' && text[0] <= '9')
}

func atoi(text string) int {
	v, err := strconv.Atoi(text)
	if err != nil {
		panic(err)
	}
	return v
}

func value(text string, values map[string]int) int {
	if isNumber(text) {
		return atoi(text)
	}
	v, ok := values[text]
	if !ok {
		panic("no value named " + text)
	}
	return v
}

func truth(b bool) int {
	if b {
		return 1
	}
	return 0
}

// evaluate runs the program on one input. Each line is [result, left, op, right] or, for a choice,
// [result, condition, "?", if true, if false]. The value of the last line is returned.
func evaluate(program [][]string, names []string, args []int) int {
	values := map[string]int{}
	for i := 0; i < len(names); i++ {
		values[names[i]] = args[i]
	}
	last := 0
	for _, line := range program {
		left := value(line[leftCol], values)
		op := line[opCol]
		if op == "?" {
			if left != 0 {
				last = value(line[rightCol], values)
			} else {
				last = value(line[elseCol], values)
			}
		} else {
			right := value(line[rightCol], values)
			switch op {
			case "+":
				last = left + right
			case "-":
				last = left - right
			case "*":
				last = left * right
			case "<":
				last = truth(left < right)
			case "<=":
				last = truth(left <= right)
			case ">":
				last = truth(left > right)
			case ">=":
				last = truth(left >= right)
			case "==":
				last = truth(left == right)
			default:
				last = truth(left != right)
			}
		}
		values[line[resultCol]] = last
	}
	return last
}

// mutations is every single change to try, as (line, column, new text): each operator replaced by its near
// relatives, and each constant moved up and down by one.
func mutations(program [][]string) []change {
	var changes []change
	for at := 0; at < len(program); at++ {
		line := program[at]
		for _, other := range swaps(line[opCol]) {
			changes = append(changes, change{at, opCol, other})
		}
		for column := leftCol; column < len(line); column++ {
			if column != opCol && isNumber(line[column]) {
				changes = append(changes, change{at, column, strconv.Itoa(atoi(line[column]) + 1)})
				changes = append(changes, change{at, column, strconv.Itoa(atoi(line[column]) - 1)})
			}
		}
	}
	return changes
}

// firstFailure is the number of the first test the program fails, or -1 if it passes them all.
func firstFailure(program [][]string, names []string, tests []test) int {
	for k := 0; k < len(tests); k++ {
		if evaluate(program, names, tests[k].args) != tests[k].expect {
			return k
		}
	}
	return -1
}

// mutationScore runs the suite on every mutant. Return how many were killed and how many there were.
func mutationScore(program [][]string, names []string, tests []test, code, results *algoviz.Grid,
	t *algoviz.Tracer) (int, int) {
	killed := 0
	changes := mutations(program)
	for number := 0; number < len(changes); number++ {
		at := changes[number].line
		column := changes[number].column
		text := changes[number].text
		original := program[at][column]
		program[at][column] = text // make the mutant
		code.SetText(at, column, text)
		code.Mark(at, column, "pivot")
		row := results.AddRow(strconv.Itoa(number+1) + ": line " + strconv.Itoa(at+1) + ", " + original + " to " + text)
		failed := firstFailure(program, names, tests)
		last := failed
		if failed < 0 {
			last = len(tests) - 1
		}
		for k := 0; k <= last; k++ { // a run stops at the first failing test
			if k == failed {
				results.SetText(row, k, "fail")
			} else {
				results.SetText(row, k, "pass")
			}
		}
		if failed >= 0 {
			killed++
			results.SetText(row, len(tests), "dead")
			results.Mark(row, len(tests), "done")
		} else {
			results.SetText(row, len(tests), "live")
			results.Mark(row, len(tests), "rejected")
		}
		program[at][column] = original // and put the code back
		code.SetText(at, column, original)
		code.Mark(at, column, "idle")
		t.Set("killed", strconv.Itoa(killed)+" of "+strconv.Itoa(number+1))
	}
	return killed, len(changes)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Killed")
	t.Legend("rejected", "Survived")
	t.Legend("pivot", "Mutated")
	lines := input.Get("program").Items()
	program := make([][]string, len(lines))
	var rows []string
	for at := 0; at < len(lines); at++ {
		program[at] = lines[at].Strs()
		rows = append(rows, strconv.Itoa(at+1))
	}
	names := input.Get("inputs").Strs()
	var tests []test
	var labels []string
	for _, item := range input.Get("tests").Items() {
		args := item.Get("args").Ints()
		expect := item.Get("expect").Int()
		tests = append(tests, test{args, expect})
		var parts []string
		for _, arg := range args {
			parts = append(parts, strconv.Itoa(arg))
		}
		labels = append(labels, "f("+strings.Join(parts, ", ")+") = "+strconv.Itoa(expect))
	}
	code := t.Table("program", rows, []string{"result", "left", "op", "right", "else"})
	for at := 0; at < len(program); at++ {
		for column := 0; column < len(program[at]); column++ {
			code.SetText(at, column, program[at][column])
		}
	}
	columns := append([]string{}, labels...)
	columns = append(columns, "verdict")
	results := t.Table("mutants", []string{}, columns)
	failed := firstFailure(program, names, tests)
	if failed >= 0 {
		t.Note("The unchanged program fails test " + strconv.Itoa(failed+1) + " (" + labels[failed] +
			"): the suite must pass before mutants mean anything")
		return
	}
	t.Note("The unchanged program passes all " + strconv.Itoa(len(tests)) +
		" tests. Now change it, one small thing at a time")
	killed, total := mutationScore(program, names, tests, code, results, t)
	if total == 0 {
		t.Note("There is nothing to mutate in this program")
	} else if killed == total {
		t.Note("All " + strconv.Itoa(total) + " mutants are killed: every small change to the code makes some test fail")
	} else {
		alive := total - killed
		survive := "mutants survive"
		those := "those changes"
		if alive == 1 {
			survive = "mutant survives"
			those = "that change"
		}
		t.Note("Mutation score " + strconv.Itoa(killed) + " of " + strconv.Itoa(total) + ": " + strconv.Itoa(alive) + " " +
			survive + ", so the tests would not notice " + those + " to the code")
	}
}
