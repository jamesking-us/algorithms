// The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
// repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
// same call returning the same result several times in a row). The model here is a stand-in: a short
// table of rules that looks only at the results of the last turn. A token is a word.
package agentloop

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	roleCol    = 0 // the columns of the transcript
	tokensCol  = 1
	contextCol = 2
	hitsCol    = 0 // the columns of the files table
	readsCol   = 1
	firedCol   = 0 // the column of the rules table
)

// rule is one line of the stand-in model. after is "user" or the tool whose result came last; has is a word
// the last results must hold, or "" for any; no calls means: answer.
type rule struct {
	after  string
	has    string
	calls  [][]string
	answer string
}

// message is a message of the transcript.
type message struct {
	role    string
	content string
}

// outcome is why the loop stopped ("answered", "max turns" or "doom loop"), the answer ("" if there is none),
// the number of turns, and the transcript.
type outcome struct {
	reason   string
	answer   string
	turns    int
	messages []message
}

func split(text string) []string {
	var words []string
	for _, word := range strings.Split(text, " ") {
		if word != "" {
			words = append(words, word)
		}
	}
	return words
}

// show is the calls of one turn as text: "read a.txt; read b.txt".
func show(calls [][]string) string {
	var parts []string
	for _, call := range calls {
		parts = append(parts, strings.Join(call, " "))
	}
	return strings.Join(parts, "; ")
}

// number is the value of a word of one to six digits, or -1 if it is anything else.
func number(word string) int {
	if len(word) < 1 || len(word) > 6 {
		return -1
	}
	value := 0
	for i := 0; i < len(word); i++ {
		ch := word[i]
		if ch < '0' || ch > '9' {
			return -1
		}
		value = value*10 + int(ch-'0')
	}
	return value
}

// fill replaces a placeholder: "$2" stands for the second word of the last results, "?" if there is none.
func fill(word string, seen []string) string {
	if len(word) == 2 && word[0] == '$' && word[1] >= '1' && word[1] <= '9' {
		k := int(word[1] - '1')
		if k < len(seen) {
			return seen[k]
		}
		return "?"
	}
	return word
}

// describe is a rule as one line of text, for the rules table.
func describe(r rule) string {
	when := "after " + r.after
	if r.has != "" {
		when += " with " + r.has
	}
	if len(r.calls) == 0 {
		return when + ": answer " + r.answer
	}
	return when + ": " + show(r.calls)
}

// scriptedModel is the stand-in for a language model: the number of the first rule that fits what came last,
// or -1. after is "user" or the tool whose result came last, and seen the words of the last results.
func scriptedModel(rules []rule, after string, seen []string) int {
	for k := 0; k < len(rules); k++ {
		r := rules[k]
		if r.after == after && (r.has == "" || slices.Contains(seen, r.has)) {
			return k
		}
	}
	return -1
}

// environment is a few named files, and the tools that work on them.
type environment struct {
	names    []string
	contents []string
	table    *algoviz.Grid
}

func newEnvironment(t *algoviz.Tracer, names, contents []string) *environment {
	var labels []string
	for f := 0; f < len(names); f++ {
		labels = append(labels, names[f]+": "+contents[f])
	}
	return &environment{names: names, contents: contents, table: t.Table("files", labels, []string{"hits", "reads"})}
}

// runTool executes one tool call and returns its result as text.
func (e *environment) runTool(call []string) string {
	tool := call[0]
	if tool == "search" && len(call) == 2 { // the names of the files that hold the word
		var found []string
		for f := 0; f < len(e.names); f++ {
			if slices.Contains(split(e.contents[f]), call[1]) {
				e.table.Set(f, hitsCol, e.table.Value(f, hitsCol)+1)
				found = append(found, e.names[f])
			}
		}
		if len(found) == 0 {
			return "no match"
		}
		return strings.Join(found, " ")
	}
	if tool == "read" && len(call) == 2 { // the whole of one file
		for f := 0; f < len(e.names); f++ {
			if e.names[f] == call[1] {
				e.table.Set(f, readsCol, e.table.Value(f, readsCol)+1)
				return e.contents[f]
			}
		}
		return "no such file"
	}
	if tool == "add" && len(call) == 3 { // the sum of two numbers
		a := number(call[1])
		b := number(call[2])
		if a >= 0 && b >= 0 {
			return strconv.Itoa(a + b)
		}
		return "not a number"
	}
	return "no such tool"
}

// transcript is every message so far, in order. The whole of it is the context of the next model call.
type transcript struct {
	t        *algoviz.Tracer
	table    *algoviz.Grid
	messages []message
	context  int // tokens in the transcript
}

func newTranscript(t *algoviz.Tracer) *transcript {
	return &transcript{t: t, table: t.Table("transcript", []string{}, []string{"role", "tokens", "context"})}
}

// add appends a message and returns its row.
func (s *transcript) add(role, content string) int {
	s.messages = append(s.messages, message{role, content})
	row := s.table.AddRow(strconv.Itoa(len(s.messages)) + ": " + content)
	s.table.SetText(row, roleCol, role)
	switch role {
	case "user":
		s.table.Mark(row, roleCol, "target")
	case "model":
		s.table.Mark(row, roleCol, "active")
	default:
		s.table.Mark(row, roleCol, "visited")
	}
	tokens := len(split(content))
	s.table.Set(row, tokensCol, tokens)
	s.context += tokens
	s.table.Set(row, contextCol, s.context)
	s.t.Set("context tokens", s.context)
	return row
}

// agentLoop runs the loop on one task.
func agentLoop(t *algoviz.Tracer, task string, names, contents []string, rules []rule, maxTurns, repeatLimit int) outcome {
	env := newEnvironment(t, names, contents)
	var descriptions []string
	for _, r := range rules {
		descriptions = append(descriptions, describe(r))
	}
	ruleTable := t.Table("rules", descriptions, []string{"fired"})
	tr := newTranscript(t)
	tr.add("user", task)
	after := "user"     // what the model is answering: the user, or the tool whose result came last
	seen := split(task) // the words of the last results
	turns := 0
	read := 0      // tokens the model has read over all its calls
	previous := "" // the calls and results of the turn before
	repeats := 0
	for {
		if turns == maxTurns {
			t.Note("The turn limit of " + strconv.Itoa(maxTurns) + " is reached: the harness stops the loop without an answer")
			return outcome{"max turns", "", turns, tr.messages}
		}
		turns++
		t.Set("turn", turns)
		read += tr.context // every call reads the whole transcript again
		t.Set("tokens read", read)
		k := scriptedModel(rules, after, seen)
		if k >= 0 {
			ruleTable.Set(k, firedCol, ruleTable.Value(k, firedCol)+1)
		}
		if k < 0 || len(rules[k].calls) == 0 { // no tool call: this is the answer, and the loop ends
			answer := "I do not know"
			if k >= 0 {
				var words []string
				for _, word := range split(rules[k].answer) {
					words = append(words, fill(word, seen))
				}
				answer = strings.Join(words, " ")
			}
			last := tr.add("model", answer)
			tr.table.Mark(last, roleCol, "done")
			return outcome{"answered", answer, turns, tr.messages}
		}
		var calls [][]string
		for _, call := range rules[k].calls {
			var filled []string
			for _, word := range call {
				filled = append(filled, fill(word, seen))
			}
			calls = append(calls, filled)
		}
		tr.add("model", show(calls))
		if len(calls) > 1 {
			t.Note("One turn asks for " + strconv.Itoa(len(calls)) +
				" tool calls that do not depend on each other: the harness may run them at the same time")
		}
		var results []string
		row := 0
		for _, call := range calls {
			result := env.runTool(call)
			row = tr.add("tool", result)
			results = append(results, result)
		}
		out := show(calls) + " => " + strings.Join(results, "; ")
		if out == previous {
			repeats++
		} else {
			repeats = 1
		}
		previous = out
		if repeats == repeatLimit {
			tr.table.Mark(row, roleCol, "rejected")
			t.Note("The same call has returned the same result " + strconv.Itoa(repeats) +
				" times in a row: the repeat detector stops the loop")
			return outcome{"doom loop", "", turns, tr.messages}
		}
		after = calls[len(calls)-1][0]
		seen = split(strings.Join(results, " "))
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "User")
	t.Legend("active", "Model")
	t.Legend("visited", "Tool result")
	t.Legend("done", "Final answer")
	t.Legend("rejected", "Loop stopped")
	var names, contents []string
	for _, file := range input.Get("files").Items() {
		names = append(names, file.At(0).Str())
		contents = append(contents, file.At(1).Str())
	}
	var rules []rule
	for _, item := range input.Get("rules").Items() {
		var calls [][]string
		for _, call := range item.Get("calls").Items() {
			calls = append(calls, call.Strs())
		}
		rules = append(rules, rule{item.Get("after").Str(), item.Get("has").Str(), calls, item.Get("answer").Str()})
	}
	agentLoop(t, input.Get("task").Str(), names, contents, rules, input.Get("max_turns").Int(),
		input.Get("repeat_limit").Int())
}
