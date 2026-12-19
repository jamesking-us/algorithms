// Regular expressions by backtracking: try one way to match, and when it fails, go back and try the
// next.
package backtrackingregex

import (
	"strconv"

	"algoviz"
)

// matcher matches a whole text against an expression of characters, `.` and the repetitions `*`,
// `+` and `?`.
//
// A repetition applies to the single character or `.` before it. Repetitions are greedy: they try
// to take as many characters as they can, and give them back one at a time.
type matcher struct {
	regex *algoviz.Text
	text  *algoviz.Text
	t     *algoviz.Tracer
	calls int
}

// one says whether the character or `.` at regex[r] matches text[i].
func (m *matcher) one(r, i int) bool {
	if i >= m.text.Len() {
		return false
	}
	if m.regex.Peek(r) == '.' {
		return true
	}
	return m.regex.Equal(r, m.text, i)
}

// matchHere says whether regex[r:] matches all of text[i:]. It tries each choice in turn, most
// greedy first.
func (m *matcher) matchHere(r, i int) bool {
	m.calls++
	m.t.Enter("match", "r", r, "i", i)
	m.t.Set("calls", m.calls)
	m.regex.Pointer("r", r)
	m.text.Pointer("i", i)
	found := m.attempt(r, i)
	m.t.Exit()
	return found
}

func (m *matcher) attempt(r, i int) bool {
	if r == m.regex.Len() {
		return i == m.text.Len() // the expression is used up: the text must be too
	}
	var op byte
	if r+1 < m.regex.Len() {
		op = m.regex.Peek(r + 1)
	}
	if op != '?' && op != '*' && op != '+' { // a single character or `.`
		return m.one(r, i) && m.matchHere(r+1, i+1)
	}
	// A repetition: the range named after it shows the characters it has taken.
	piece := string([]byte{m.regex.Peek(r), op}) + " at " + strconv.Itoa(r)
	if op == '?' { // take one, or else take none
		if m.one(r, i) {
			m.text.Range(piece, i, i)
			if m.matchHere(r+2, i+1) {
				return true
			}
			m.text.Range(piece, i, i-1)
		}
		return m.matchHere(r+2, i)
	}
	// * and +: take as many as possible, then give them back one at a time.
	fewest := 0
	if op == '+' {
		fewest = 1
	}
	most := 0
	for m.one(r, i+most) {
		most++
	}
	for taken := most; taken >= fewest; taken-- {
		m.text.Range(piece, i, i+taken-1) // empty, and so not shown, when nothing is taken
		if m.matchHere(r+2, i+taken) {
			return true
		}
	}
	if fewest > 0 {
		m.text.Range(piece, i, i-1) // + never tries taking none, so its range is still showing
	}
	return false
}

func (m *matcher) matches() bool {
	found := m.matchHere(0, 0)
	m.regex.Pointer("r", -1)
	m.text.Pointer("i", -1)
	if found {
		m.text.Range("match", 0, m.text.Len()-1)
		m.t.Note("It matches, after " + strconv.Itoa(m.calls) + " calls")
	} else {
		m.t.Note("Every choice has been tried, in " + strconv.Itoa(m.calls) + " calls: no match")
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	regex := t.Text("regex", input.Get("regex").Str())
	text := t.Text("text", input.Get("text").Str())
	(&matcher{regex: regex, text: text, t: t}).matches()
}
