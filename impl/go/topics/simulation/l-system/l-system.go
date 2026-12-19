// L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.
//
// The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
// the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
// [ saves the turtle's position and heading on a stack and ] returns to the saved state, which
// is how a word draws branches. Other symbols only steer the rewriting.
package lsystem

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const longestShown = 20 // longer words are rewritten without being shown

// snap rounds to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up.
func snap(v float64) float64 {
	return math.Floor(v*1e9+0.5) / 1e9
}

func replacement(rules map[byte]string, symbol byte) string {
	if rule, ok := rules[symbol]; ok {
		return rule
	}
	return string(symbol)
}

// rewrite makes one generation: every symbol replaced by its rule, all at once.
func rewrite(word string, rules map[byte]string) string {
	var after strings.Builder
	for i := 0; i < len(word); i++ {
		after.WriteString(replacement(rules, word[i]))
	}
	return after.String()
}

// rewriteShown does the same, symbol by symbol, on texts that are shown.
func rewriteShown(before, after *algoviz.Text, rules map[byte]string) {
	for i := 0; i < before.Len(); i++ {
		symbol := before.Get(i)
		after.Append(replacement(rules, symbol))
	}
}

// grow rewrites the axiom generations times. Returns the word and, if it is short enough to be shown, its text.
func grow(t *algoviz.Tracer, axiom string, rules map[byte]string, generations int) (string, *algoviz.Text) {
	first := t.Text("generation 0", axiom)
	shown := first
	word := axiom
	for generation := 1; generation <= generations; generation++ {
		after := rewrite(word, rules)
		if shown != nil && len(after) <= longestShown {
			text := t.Text("generation "+strconv.Itoa(generation), "")
			text.Align(first, 0)
			rewriteShown(shown, text, rules)
			shown = text
		} else if shown != nil {
			t.Note("Generation " + strconv.Itoa(generation) + " has " + strconv.Itoa(len(after)) +
				" symbols: too long to show, so it is rewritten off screen.")
			shown = nil
		}
		word = after
		t.Set("generation", generation)
		t.Set("symbols", len(word))
	}
	return word, shown
}

// draw walks the turtle along the word, one unit per step. Returns the number of steps drawn.
func draw(plane *algoviz.Plane, saved *algoviz.Stack[int], word string, text *algoviz.Text, angle, heading float64) int {
	turn := angle * fmath.Pi / 180.0
	direction := heading * fmath.Pi / 180.0
	x := 0.0 // the turtle is at the end of the line being drawn
	y := 0.0
	stroke := 0
	plane.Extend("stroke 0", x, y)
	var states [][3]float64 // what each point on the saved stack stands for
	steps := 0
	for i := 0; i < len(word); i++ {
		symbol := word[i]
		if text != nil {
			text.Pointer("turtle", i)
		}
		switch symbol {
		case 'F', 'G':
			x = snap(x + fmath.Cos(direction))
			y = snap(y + fmath.Sin(direction))
			plane.Extend("stroke "+strconv.Itoa(stroke), x, y)
			steps++
		case '+':
			direction += turn // turn left
		case '-':
			direction -= turn // turn right
		case '[':
			states = append(states, [3]float64{x, y, direction})
			saved.Push(plane.Add(x, y)) // a dot marks the saved position
		case ']':
			state := states[len(states)-1]
			states = states[:len(states)-1]
			x = state[0]
			y = state[1]
			direction = state[2]
			plane.Remove(saved.Pop())
			stroke++ // the turtle jumped back: the next steps start a new line
			plane.Extend("stroke "+strconv.Itoa(stroke), x, y)
		}
	}
	if text != nil {
		text.Pointer("turtle", -1)
	}
	return steps
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	rules := map[byte]string{}
	for _, rule := range input.Get("rules").Items() {
		rules[rule.At(0).Str()[0]] = rule.At(1).Str()
	}
	word, shown := grow(t, input.Get("axiom").Str(), rules, input.Get("generations").Int())
	plane := t.Plane("drawing", input.Get("plane"))
	saved := t.Stack("saved")
	steps := draw(plane, saved, word, shown, input.Get("angle").Float(), input.Get("heading").Float())
	t.Set("steps drawn", steps)
}
