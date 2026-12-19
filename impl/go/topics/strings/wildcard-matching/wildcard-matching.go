// Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match
// the whole text?
//
// Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
// with two pointers that backs up to the last * whenever the characters disagree.
package wildcardmatching

import (
	"strconv"

	"algoviz"
)

// labels is an empty label, then one label per character.
func labels(s string) []string {
	out := []string{""}
	for k := 0; k < len(s); k++ {
		out = append(out, s[k:k+1])
	}
	return out
}

// matchTable: row i, column j of the table is 1 if the first i characters of the pattern match the
// first j of the text.
func matchTable(text, pattern *algoviz.Text, t *algoviz.Tracer) bool {
	n := text.Len()
	m := pattern.Len()
	table := t.Table("matches", labels(pattern.String()), labels(text.String()))
	table.Set(0, 0, 1) // the empty pattern matches the empty text
	for j := 1; j <= n; j++ {
		table.Set(0, j, 0) // and nothing longer
	}
	for i := 1; i <= m; i++ {
		p := pattern.Get(i - 1)
		for j := 0; j <= n; j++ {
			var value int
			if p == '*' {
				// The * matches nothing (the row above), or one more character than it did to the left.
				above := table.Get(i-1, j)
				if above == 1 {
					value = 1
				} else if j > 0 {
					value = table.Get(i, j-1)
				} else {
					value = 0
				}
			} else if j == 0 {
				value = 0 // a ? or a letter needs a character
			} else if p == '?' || text.Equal(j-1, pattern, i-1) {
				value = table.Get(i-1, j-1) // this character matches: the rest must match without it
			} else {
				value = 0
			}
			table.Set(i, j, value)
		}
	}
	matched := table.Value(m, n) == 1
	if matched {
		traceBack(table, pattern, text)
	} else {
		table.Mark(m, n, "rejected")
	}
	return matched
}

// traceBack follows one way the pattern matches back from the corner, marking the cells it passes
// through.
func traceBack(table *algoviz.Grid, pattern, text *algoviz.Text) {
	i := pattern.Len()
	j := text.Len()
	table.Mark(i, j, "path")
	for i > 0 || j > 0 {
		if i > 0 && pattern.Peek(i-1) == '*' {
			if j > 0 && table.Value(i, j-1) == 1 {
				text.Mark(j-1, "visited") // swallowed by the *
				j--
			} else {
				i--
			}
		} else {
			text.Mark(j-1, "done") // matched by a letter or a ?
			i--
			j--
		}
		table.Mark(i, j, "path")
	}
}

// matchGreedy matches characters left to right. On a mismatch, it lets the last * swallow one more
// character and retries after it.
func matchGreedy(text, pattern *algoviz.Text, t *algoviz.Tracer) bool {
	n := text.Len()
	m := pattern.Len()
	i := 0        // the next character of the text
	j := 0        // the next character of the pattern
	star := -1    // where the last * seen in the pattern is, or -1
	starFrom := 0 // where in the text that * begins
	resume := 0   // where in the text the pattern after the * starts: the * swallowed the characters between
	for i < n {
		text.Pointer("i", i)
		pattern.Pointer("j", j)
		var p byte
		if j < m {
			p = pattern.Get(j)
		}
		if p == '*' {
			if resume > starFrom {
				text.Range("star span", 0, -1) // the earlier * is settled
			}
			star = j // try the * on nothing first
			starFrom = i
			resume = i
			pattern.Pointer("star", star)
			j++
		} else if p != 0 && (p == '?' || text.Equal(i, pattern, j)) {
			i++
			j++
		} else if star >= 0 {
			// Back up: the last * swallows one more character, and the pattern after it starts again there.
			resume++
			text.Range("star span", starFrom, resume-1)
			i = resume
			j = star + 1
		} else {
			t.Note("Text position " + strconv.Itoa(i) + " cannot be matched and there is no * to fall back on")
			break
		}
	}
	if i == n {
		for j < m && pattern.Get(j) == '*' {
			j++ // a * left at the end matches nothing
		}
	}
	text.Pointer("i", -1)
	if j < m {
		pattern.Pointer("j", j)
	} else {
		pattern.Pointer("j", -1)
	}
	return i == n && j == m
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	pattern := t.Text("pattern", input.Get("pattern").Str())
	var matched bool
	if input.Get("method").Str() == "table" {
		t.Legend("visited", "Swallowed by *")
		t.Legend("done", "Matched")
		matched = matchTable(text, pattern, t)
	} else {
		matched = matchGreedy(text, pattern, t)
	}
	if matched {
		t.Set("match", "yes")
	} else {
		t.Set("match", "no")
	}
}
