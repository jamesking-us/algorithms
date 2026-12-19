// Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
// check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
// steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text.
package promptchaining

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	inCol   = 0 // the columns of the calls table
	outCol  = 1
	gateCol = 2
)

// step is one step of the chain. op is what the stand-in call does ("first", "upper", "append", "drop" or
// "swap"), and gate the check after it ("max", "min", "has", "lacks" or "none").
type step struct {
	op       string
	n        int
	text     string
	to       string
	gate     string
	gateN    int
	gateWord string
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

// scriptedStep is the stand-in for one model call: apply the step's rule to the words of the text.
func scriptedStep(s step, text string) string {
	words := split(text)
	switch s.op {
	case "first": // keep the first n words, as a crude summary
		if len(words) > s.n {
			words = slices.Clone(words[:s.n])
		}
	case "upper": // capitals, as a headline
		for i, word := range words {
			words[i] = strings.ToUpper(word)
		}
	case "append": // add fixed words at the end
		words = append(words, split(s.text)...)
	case "drop": // remove every copy of a word
		words = slices.DeleteFunc(words, func(word string) bool { return word == s.text })
	case "swap": // replace a word
		for i, word := range words {
			if word == s.text {
				words[i] = s.to
			}
		}
	}
	return strings.Join(words, " ")
}

// gatePasses is the check after a step: plain code, not a model.
func gatePasses(s step, text string) bool {
	words := split(text)
	switch s.gate {
	case "max":
		return len(words) <= s.gateN
	case "min":
		return len(words) >= s.gateN
	case "has":
		return slices.Contains(words, s.gateWord)
	case "lacks":
		return !slices.Contains(words, s.gateWord)
	default:
		return true // "none": no check
	}
}

// gateText is a gate as a few words, to label the edge it guards.
func gateText(s step) string {
	switch s.gate {
	case "max":
		return "at most " + strconv.Itoa(s.gateN) + " words"
	case "min":
		return "at least " + strconv.Itoa(s.gateN) + " words"
	case "has":
		return "has " + s.gateWord
	case "lacks":
		return "no " + s.gateWord
	default:
		return "no check"
	}
}

// promptChain runs the chain on the text in data. Node 0 of the graph is the input, node k the k-th step and
// the last node the output. The tokens used are the words read plus the words written, over the calls made.
// It returns the step whose gate failed (0 if none did), the text at the end, and the tokens used.
func promptChain(g *algoviz.Graph, data *algoviz.Text, calls *algoviz.Grid, t *algoviz.Tracer, steps []step) (int, string, int) {
	n := len(steps)
	for k := 0; k < n; k++ {
		g.LabelEdge(k+1, k+2, gateText(steps[k]))
	}
	g.MarkNode(0, "done")
	tokens := 0
	for k := 0; k < n; k++ {
		node := k + 1
		g.MarkEdge(node-1, node, "path")
		g.MarkNode(node, "active")
		before := data.String()
		after := scriptedStep(steps[k], before)
		data.Splice(0, len(before), after)
		row := calls.AddRow(g.Label(node))
		read := len(split(before))
		written := len(split(after))
		calls.Set(row, inCol, read)
		calls.Set(row, outCol, written)
		tokens += read + written
		t.Set("tokens used", tokens)
		if !gatePasses(steps[k], after) {
			calls.SetText(row, gateCol, "fail")
			calls.Mark(row, gateCol, "rejected")
			g.MarkNode(node, "rejected")
			g.MarkEdge(node, node+1, "rejected")
			skipped := n - node
			if skipped == 0 {
				t.Note("The gate after " + g.Label(node) + " fails (" + gateText(steps[k]) + "): nothing is delivered")
			} else {
				stepsAre := "steps are"
				if skipped == 1 {
					stepsAre = "step is"
				}
				t.Note("The gate after " + g.Label(node) + " fails (" + gateText(steps[k]) + "): the chain stops, and the " +
					strconv.Itoa(skipped) + " later " + stepsAre + " never called")
			}
			return node, after, tokens
		}
		calls.SetText(row, gateCol, "ok")
		calls.Mark(row, gateCol, "done")
		g.MarkNode(node, "done")
	}
	g.MarkEdge(n, n+1, "path")
	g.MarkNode(n+1, "done")
	return 0, data.String(), tokens
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Running")
	t.Legend("done", "Passed")
	t.Legend("rejected", "Stopped at the gate")
	t.Legend("path", "Handed on")
	g := t.Graph("chain", input.Get("graph"))
	data := t.Text("data", input.Get("text").Str())
	calls := t.Table("calls", []string{}, []string{"in", "out", "gate"})
	var steps []step
	for _, s := range input.Get("steps").Items() {
		steps = append(steps, step{s.Get("op").Str(), s.Get("n").Int(), s.Get("text").Str(),
			s.Get("to").Str(), s.Get("gate").Str(), s.Get("gate_n").Int(), s.Get("gate_word").Str()})
	}
	promptChain(g, data, calls, t, steps)
}
