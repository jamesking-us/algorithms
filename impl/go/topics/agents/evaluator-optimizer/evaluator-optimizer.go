// Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
// concrete rules and reports the first failures, the generator repairs what the report names, and the
// two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
// generator is a stand-in for a model, with one fixed repair for each kind of rule.
package evaluatoroptimizer

import (
	"strconv"
	"strings"

	"algoviz"
)

// rule is one acceptance criterion. kind is "min", "max", "digit", "upper", "nospace", "ends" or "without";
// n is the length for "min" and "max", ch the character for "ends" and "without".
type rule struct {
	kind string
	n    int
	ch   string
}

// ruleName is a rule in words, as a column heading.
func ruleName(r rule) string {
	switch r.kind {
	case "min":
		return "length >= " + strconv.Itoa(r.n)
	case "max":
		return "length <= " + strconv.Itoa(r.n)
	case "digit":
		return "has a digit"
	case "upper":
		return "starts with a capital"
	case "nospace":
		return "no spaces"
	case "ends":
		return "ends with " + r.ch
	default:
		return "no " + r.ch // "without"
	}
}

// passes: does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer.
func passes(r rule, text string) bool {
	switch r.kind {
	case "min":
		return len(text) >= r.n
	case "max":
		return len(text) <= r.n
	case "digit":
		for i := 0; i < len(text); i++ {
			if text[i] >= '0' && text[i] <= '9' {
				return true
			}
		}
		return false
	case "upper":
		return len(text) > 0 && text[0] >= 'A' && text[0] <= 'Z'
	case "nospace":
		return strings.IndexByte(text, ' ') < 0
	case "ends":
		return len(text) > 0 && text[len(text)-1:] == r.ch
	default: // "without"
		return !strings.Contains(text, r.ch)
	}
}

// scriptedRepair is the stand-in for the generator: change the draft so that it satisfies the one rule
// named, with no regard for any other rule.
func scriptedRepair(draft *algoviz.Text, r rule) {
	switch r.kind {
	case "min":
		if draft.Len() < r.n {
			draft.Append(strings.Repeat("x", r.n-draft.Len()))
		}
	case "max":
		if draft.Len() > r.n {
			draft.Remove(r.n, draft.Len()-r.n)
		}
	case "digit":
		draft.Append("7")
	case "upper":
		if draft.Len() > 0 && draft.Peek(0) >= 'a' && draft.Peek(0) <= 'z' {
			draft.Set(0, draft.Peek(0)-32)
		} else {
			draft.Insert(0, "A")
		}
	case "nospace":
		for i := 0; i < draft.Len(); i++ {
			if draft.Peek(i) == ' ' {
				draft.Set(i, '-')
			}
		}
	case "ends":
		draft.Append(r.ch)
	default: // "without"
		for i := draft.Len() - 1; i >= 0; i-- {
			if string(draft.Peek(i)) == r.ch {
				draft.Remove(i, 1)
			}
		}
	}
}

// evaluate checks the text against the first checked rules, in order, stopping at the limit-th failure.
// Return the numbers of the rules that failed: the feedback.
func evaluate(checks *algoviz.Grid, row int, text string, rules []rule, checked, limit int) []int {
	var failures []int
	for k := 0; k < checked; k++ {
		if passes(rules[k], text) {
			checks.SetText(row, k, "ok")
			checks.Mark(row, k, "done")
		} else {
			checks.SetText(row, k, "no")
			checks.Mark(row, k, "rejected")
			failures = append(failures, k)
			if len(failures) == limit {
				break
			}
		}
	}
	return failures
}

// refine runs the loop on the draft. The evaluator looks at the first checked rules only and reports at
// most feedbackLimit failures a round. It returns whether the evaluator accepted, and the rounds used.
func refine(draft *algoviz.Text, checks *algoviz.Grid, t *algoviz.Tracer, rules []rule, checked, feedbackLimit,
	maxRounds int) (bool, int) {
	rounds := 0
	for {
		rounds++
		t.Set("round", rounds)
		row := checks.AddRow("round " + strconv.Itoa(rounds) + ": " + draft.String())
		failures := evaluate(checks, row, draft.String(), rules, checked, feedbackLimit)
		if len(failures) == 0 {
			return true, rounds
		}
		if rounds == maxRounds {
			return false, rounds
		}
		for _, k := range failures {
			scriptedRepair(draft, rules[k])
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Passes")
	t.Legend("rejected", "Fails")
	var rules []rule
	var names []string
	for _, r := range input.Get("rules").Items() {
		rules = append(rules, rule{r.Get("kind").Str(), r.Get("n").Int(), r.Get("ch").Str()})
		names = append(names, ruleName(rules[len(rules)-1]))
	}
	checked := input.Get("checked").Int()
	draft := t.Text("draft", input.Get("draft").Str())
	checks := t.Table("checks", []string{}, names)
	accepted, rounds := refine(draft, checks, t, rules, checked, input.Get("feedback_limit").Int(),
		input.Get("max_rounds").Int())
	if accepted {
		t.Note("Round " + strconv.Itoa(rounds) + ": the evaluator finds nothing wrong, and the loop ends with the draft accepted")
	} else {
		t.Note("Round " + strconv.Itoa(rounds) + " is the last one allowed: the loop stops with the draft still failing")
	}
	// An audit against every acceptance criterion, whatever the evaluator looked at.
	row := checks.AddRow("audit: " + draft.String())
	missed := evaluate(checks, row, draft.String(), rules, len(rules), len(rules))
	if accepted && len(missed) > 0 {
		t.Note("The evaluator looked at only " + strconv.Itoa(checked) + " of the " + strconv.Itoa(len(rules)) +
			" acceptance criteria: the draft it accepted fails " + strconv.Itoa(len(missed)) + " of the others")
	}
}
