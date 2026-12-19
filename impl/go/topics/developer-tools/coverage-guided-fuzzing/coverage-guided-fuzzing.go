// Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
// watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
// in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
// having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
// of its input, with a bug behind the last one.
package coverageguidedfuzzing

import (
	"strconv"
	"strings"

	"algoviz"
)

const shown = 5 // how many runs are shown in full before the trace skips to the ones that find something

// check is one check of the program under test: the bytes from `at` on must equal `text`.
type check struct {
	at   int
	text string
}

// checksPassed is the program under test. Each check compares some bytes of the input with a constant
// and is only reached if the one before it passed. Return how many passed; all of them means the bug.
func checksPassed(data string, checks []check) int {
	passed := 0
	for _, c := range checks {
		if c.at > len(data) || !strings.HasPrefix(data[c.at:], c.text) {
			break
		}
		passed++
	}
	return passed
}

// mutate changes the input in one place: one byte to a random value or, if there is a dictionary, half
// of the time a whole dictionary word written over the bytes at a random position.
func mutate(trial *algoviz.Text, alphabet string, dictionary []string, prng *algoviz.Prng) {
	var at int
	if len(dictionary) > 0 && prng.NextInt(2) == 1 {
		word := dictionary[prng.NextInt(len(dictionary))]
		at = prng.NextInt(trial.Len() - len(word) + 1)
		trial.Splice(at, len(word), word)
	} else {
		at = prng.NextInt(trial.Len())
		value := alphabet[prng.NextInt(len(alphabet))]
		trial.Set(at, value)
	}
	trial.Mark(at, "active")
}

// showInCorpus adds an input to the table of the corpus: its bytes, with those that pass a check marked,
// and the run that made it.
func showInCorpus(kept *algoviz.Grid, data string, checks []check, execution, passed int) {
	row := kept.AddRow(strconv.Itoa(kept.Rows() + 1))
	for i := 0; i < len(data); i++ {
		kept.SetText(row, i, data[i:i+1])
	}
	kept.Set(row, len(data), execution)
	for _, c := range checks[:passed] {
		for i := c.at; i < c.at+len(c.text); i++ {
			kept.Mark(row, i, "done")
		}
	}
}

// fuzz runs the program on up to `budget` mutated inputs, stopping at the bug. Without guidance the
// corpus never grows. It returns the runs made, the deepest check passed, and the corpus.
func fuzz(first string, checks []check, alphabet string, dictionary []string, guided bool, budget int,
	prng *algoviz.Prng, trial *algoviz.Text, coverage, kept *algoviz.Grid, t *algoviz.Tracer) (int, int, []string) {
	size := len(first)
	corpus := []string{first}
	deepest := checksPassed(first, checks)
	showInCorpus(kept, first, checks, 0, deepest)
	for branch := 0; branch <= deepest; branch++ {
		coverage.Set(0, branch, 0)
		coverage.Mark(0, branch, "done")
	}
	for execution := 1; execution <= budget; execution++ {
		if deepest == len(checks) {
			return execution - 1, deepest, corpus
		}
		skipping := execution > shown
		if execution == shown+1 {
			t.Note("Most runs reach nothing new and are thrown away. From here on only the runs that reach a " +
				"new branch are shown")
		}
		if skipping {
			t.Pause()
		}
		parent := corpus[prng.NextInt(len(corpus))]
		trial.Splice(0, size, parent)
		mutate(trial, alphabet, dictionary, prng)
		child := trial.String()
		passed := checksPassed(child, checks)
		t.Set("checks this run passed", passed)
		if passed > deepest { // this run reached a branch that no run before it did
			if skipping {
				t.Resume()
				trial.Splice(0, size, child) // show what the skipped steps arrived at
				t.Set("checks this run passed", passed)
			}
			t.Set("runs", execution)
			for branch := deepest + 1; branch <= passed; branch++ {
				coverage.Set(0, branch, execution)
				coverage.Mark(0, branch, "done")
			}
			deepest = passed
			if guided {
				corpus = append(corpus, child)
				showInCorpus(kept, child, checks, execution, passed)
			}
		}
		t.Resume()
	}
	t.Set("runs", budget)
	return budget, deepest, corpus
}

// describe is a check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several.
func describe(c check) string {
	if len(c.text) == 1 {
		return "[" + strconv.Itoa(c.at) + "]=" + c.text
	}
	return "[" + strconv.Itoa(c.at) + ".." + strconv.Itoa(c.at+len(c.text)-1) + "]=" + c.text
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Check passed")
	t.Legend("active", "Mutated")
	first := input.Get("first_input").Str()
	var checks []check
	for _, c := range input.Get("checks").Items() {
		checks = append(checks, check{c.Get("at").Int(), c.Get("text").Str()})
	}
	dictionary := input.Get("dictionary").Strs()
	guided := input.Get("guided").Bool()
	budget := input.Get("budget").Int()
	trial := t.Text("input", first)
	branches := []string{"start"}
	for _, c := range checks {
		branches = append(branches, describe(c))
	}
	coverage := t.Table("coverage", []string{"first reached by run"}, branches)
	columns := []string{}
	for i := 0; i < len(first); i++ {
		columns = append(columns, "byte "+strconv.Itoa(i))
	}
	columns = append(columns, "made by run")
	kept := t.Table("corpus", []string{}, columns)
	runs, deepest, corpus := fuzz(first, checks, input.Get("alphabet").Str(), dictionary, guided, budget,
		algoviz.NewPrng(uint64(input.Get("seed").Int())), trial, coverage, kept, t)
	inputs := len(corpus)
	if deepest == len(checks) {
		plural := ""
		if inputs > 1 {
			plural = "s"
		}
		t.Note("Run " + strconv.Itoa(runs) + " passes every check and reaches the bug. The corpus holds " +
			strconv.Itoa(inputs) + " input" + plural)
	} else if !guided {
		t.Note(strconv.Itoa(budget) + " runs, and check " + strconv.Itoa(deepest+1) + " never passed. Without " +
			"coverage feedback every run starts again from the first input, so a byte that was right is never kept")
	} else if len(checks[deepest].text) > 1 {
		t.Note(strconv.Itoa(budget) + " runs, and check " + strconv.Itoa(deepest+1) + " never passed. It compares " +
			strconv.Itoa(len(checks[deepest].text)) +
			" bytes at once: getting one of them right reaches no new branch, so nothing is kept to build on")
	} else {
		t.Note("The budget of " + strconv.Itoa(budget) + " runs is spent before check " + strconv.Itoa(deepest+1) +
			" passed")
	}
}
