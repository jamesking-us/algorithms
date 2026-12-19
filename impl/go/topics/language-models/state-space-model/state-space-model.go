// A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
// a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
// every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
// from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
// the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
// Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
// and reads all of them for every new one, while the state's work per token never grows.
//
// The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
// are the real mechanism, at toy size.
package statespacemodel

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const (
	keepCol  = 0 // the columns of the state table
	writeCol = 1
	stateCol = 2
)

// decimal is the number to two decimal places without trailing zeros, written the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Abs(value)*100.0 + 0.5)
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// token is a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?").
type token struct {
	text  string
	star  bool
	wipe  bool
	query bool
	value int
}

func atoi(s string) int {
	v, err := strconv.Atoi(s)
	if err != nil {
		panic(err)
	}
	return v
}

func newToken(text string) token {
	tok := token{text: text}
	tok.star = strings.HasPrefix(text, "*")
	tok.wipe = text == "x"
	tok.query = text == "?"
	switch {
	case tok.star:
		tok.value = atoi(text[1:])
	case tok.wipe || tok.query:
		tok.value = 0
	default:
		tok.value = atoi(text)
	}
	return tok
}

// gate is a gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has.
func gate(weights []float64, tok token) float64 {
	total := weights[0]
	if tok.star {
		total += weights[1]
	}
	if tok.wipe {
		total += weights[2]
	}
	return fmath.Sigmoid(total)
}

// recallTarget is what the question asks for: the value of the last starred token, or 0 if a wipe came after it.
func recallTarget(tokens []token) int {
	target := 0
	for _, tok := range tokens {
		if tok.star {
			target = tok.value
		}
		if tok.wipe {
			target = 0
		}
	}
	return target
}

// attend is causal attention from position upto over every position up to it: the score of a starred token is
// starScore, of any other 0; the answer is the softmax-weighted sum of the values.
func attend(tokens []token, upto int, starScore float64) float64 {
	top := 0.0
	for i := 0; i <= upto; i++ {
		if tokens[i].star {
			top = starScore
		}
	}
	total := 0.0
	mixed := 0.0
	for i := 0; i <= upto; i++ {
		score := 0.0
		if tokens[i].star {
			score = starScore
		}
		weight := fmath.Exp(score - top)
		total += weight
		mixed += weight * float64(tokens[i].value)
	}
	return mixed / total
}

// stateSpace holds fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective
// channel whose a and b are gates computed from each token. The input u of every channel is the value of a
// starred token and 0 for any other: the projection that a real layer would learn, set by hand here.
type stateSpace struct {
	decays    []float64
	selective bool
	keep      []float64
	write     []float64
	names     []string
	table     *algoviz.Grid
	h         []float64
	keepMark  string // the marks the selective channel's gates show
	writeMark string
}

func newStateSpace(t *algoviz.Tracer, decays []float64, selective bool, keep, write []float64) *stateSpace {
	s := &stateSpace{decays: decays, selective: selective, keep: keep, write: write, keepMark: "idle", writeMark: "idle"}
	for _, a := range decays {
		s.names = append(s.names, "a="+decimal(a))
	}
	if selective {
		s.names = append(s.names, "selective")
	}
	s.table = t.Table("state", s.names, []string{"keep a", "write b", "h"})
	s.h = make([]float64, len(s.names))
	for c := 0; c < len(decays); c++ {
		s.table.SetReal(c, keepCol, decays[c])
		s.table.SetReal(c, writeCol, 1.0)
		s.table.SetReal(c, stateCol, 0.0)
	}
	if selective {
		s.table.SetReal(len(decays), stateCol, 0.0)
	}
	return s
}

// step updates every channel with one token.
func (s *stateSpace) step(tok token) {
	u := 0.0
	if tok.star {
		u = float64(tok.value)
	}
	for c := 0; c < len(s.decays); c++ {
		s.h[c] = s.decays[c]*s.h[c] + u
		s.table.SetReal(c, stateCol, s.h[c])
	}
	if s.selective {
		c := len(s.decays)
		a := gate(s.keep, tok)
		b := gate(s.write, tok)
		s.h[c] = a*s.h[c] + b*float64(tok.value)
		s.table.SetReal(c, keepCol, a)
		s.table.SetReal(c, writeCol, b)
		s.table.SetReal(c, stateCol, s.h[c])
		newKeepMark := "idle"
		if a < 0.5 {
			newKeepMark = "rejected" // a closed keep gate forgets
		}
		newWriteMark := "idle"
		if b > 0.5 {
			newWriteMark = "active" // an open write gate stores the token
		}
		if newKeepMark != s.keepMark {
			s.table.Mark(c, keepCol, newKeepMark)
			s.keepMark = newKeepMark
		}
		if newWriteMark != s.writeMark {
			s.table.Mark(c, writeCol, newWriteMark)
			s.writeMark = newWriteMark
		}
	}
}

func rightOrWrong(right bool) string {
	if right {
		return "right"
	}
	return "wrong"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Marked to remember")
	t.Legend("rejected", "Wipe / forget")
	t.Legend("active", "Write")
	var tokens []token
	for _, word := range strings.Fields(input.Get("tokens").Str()) {
		tokens = append(tokens, newToken(word))
	}
	n := len(tokens)
	values := make([]int, n)
	var labels []string
	for i := 0; i < n; i++ {
		values[i] = tokens[i].value
		labels = append(labels, tokens[i].text)
	}
	strip := t.LabelledArray("tokens", values, labels)
	for i := 0; i < n; i++ {
		if tokens[i].star {
			strip.Mark(i, "target")
		}
		if tokens[i].wipe {
			strip.Mark(i, "rejected")
		}
	}
	model := newStateSpace(t, input.Get("decays").Floats(), input.Get("selective").Bool(),
		input.Get("keep_gate").Floats(), input.Get("write_gate").Floats())
	names := model.names
	memory := t.Plot("memory", names, "token", "state h")
	var cost *algoviz.Plot
	if input.Get("show_cost").Bool() {
		cost = t.Plot("work per token", []string{"state", "attention"}, "token", "multiply-adds")
	}
	stateWork := 2 * len(names) // each channel: one multiply for a*h, one for b*u
	for i := 0; i < n; i++ {
		tok := tokens[i]
		strip.Pointer("t", i)
		if tok.query {
			break
		}
		model.step(tok)
		for c := 0; c < len(names); c++ {
			memory.Add(names[c], float64(i+1), model.h[c])
		}
		if tok.star || tok.wipe {
			memory.Reference("to recall", float64(tok.value))
		}
		if cost != nil {
			cost.Add("state", float64(i+1), float64(stateWork))
			cost.Add("attention", float64(i+1), float64(2*(i+1))) // a score and a weighted value for every token so far
		}
	}
	end := n
	if tokens[n-1].query {
		end = n - 1
	}
	strip.Pointer("t", -1)
	expected := recallTarget(tokens)
	for c := 0; c < len(names); c++ {
		answer := model.h[c]
		right := math.Abs(answer-float64(expected)) < 0.5
		if right {
			model.table.Mark(c, stateCol, "done")
		} else {
			model.table.Mark(c, stateCol, "rejected")
		}
		t.Note(names[c] + " answers " + decimal(answer) + ": " + rightOrWrong(right) +
			", the value to recall is " + strconv.Itoa(expected))
	}
	if input.Get("attention").Bool() {
		answer := attend(tokens, end-1, input.Get("star_score").Float())
		right := math.Abs(answer-float64(expected)) < 0.5
		t.Note("Attention over all " + strconv.Itoa(end) + " tokens answers " + decimal(answer) + ": " + rightOrWrong(right) +
			". It kept " + strconv.Itoa(end) + " keys and values; the state kept " + strconv.Itoa(len(names)) + " number(s)")
	}
}
