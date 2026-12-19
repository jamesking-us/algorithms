// Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide.
package boyermoorehorspool

import (
	"strconv"
	"strings"

	"algoviz"
)

// joined writes the positions separated by commas.
func joined(found []int) string {
	parts := make([]string, len(found))
	for k, position := range found {
		parts[k] = strconv.Itoa(position)
	}
	return strings.Join(parts, ", ")
}

// distinctCharacters gives the characters of the pattern, each once, in order of first appearance.
func distinctCharacters(pattern *algoviz.Text) string {
	var seen []byte
	for k := 0; k < pattern.Len(); k++ {
		if strings.IndexByte(string(seen), pattern.Peek(k)) < 0 {
			seen = append(seen, pattern.Peek(k))
		}
	}
	return string(seen)
}

// columnOf is the table column for a character: its own, or the last one if the pattern does not
// contain it.
func columnOf(alphabet string, ch byte) int {
	index := strings.IndexByte(alphabet, ch)
	if index >= 0 {
		return index
	}
	return len(alphabet)
}

// shiftTable says how far the pattern may slide when a given character of the text is under its
// last position.
//
// A character that occurs in the pattern, not counting the pattern's last position, slides
// the pattern until its rightmost such occurrence is under that text character. Any other
// character lets the pattern slide past it: the whole length.
func shiftTable(pattern *algoviz.Text, alphabet string, t *algoviz.Tracer) *algoviz.Grid {
	m := pattern.Len()
	var labels []string
	for i := 0; i < len(alphabet); i++ {
		labels = append(labels, alphabet[i:i+1])
	}
	labels = append(labels, "other")
	shift := t.Table("shift", []string{"shift"}, labels)
	for column := 0; column < len(labels); column++ {
		shift.Set(0, column, m)
	}
	for k := 0; k < m-1; k++ {
		ch := pattern.Get(k)
		shift.Set(0, columnOf(alphabet, ch), m-1-k) // a later occurrence overwrites an earlier one
	}
	return shift
}

// findAll gives every position of the text at which the pattern occurs.
func findAll(text, pattern *algoviz.Text, alphabet string, shift *algoviz.Grid, t *algoviz.Tracer) []int {
	n := text.Len()
	m := pattern.Len()
	var found []int
	start := 0
	for start+m <= n {
		pattern.Align(text, start)
		k := m - 1
		for k >= 0 && text.Equal(start+k, pattern, k) { // right to left
			k--
		}
		if k < 0 {
			found = append(found, start)
			for i := start; i < start+m; i++ {
				text.Mark(i, "done")
			}
			t.Set("matches", joined(found))
		}
		last := text.Get(start + m - 1) // the text character under the pattern's last position
		start += shift.Get(0, columnOf(alphabet, last))
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	pattern := t.Text("pattern", input.Get("pattern").Str())
	alphabet := distinctCharacters(pattern)
	shift := shiftTable(pattern, alphabet, t)
	found := findAll(text, pattern, alphabet, shift, t)
	if len(found) == 0 {
		t.Note("The pattern does not occur in the text")
	}
}
