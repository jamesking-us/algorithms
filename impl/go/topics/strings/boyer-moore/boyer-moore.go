// Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad
// character and good suffix.
package boyermoore

import (
	"strconv"
	"strings"

	"algoviz"
)

// The rows of the good-suffix table: one column for each position of the pattern.
const suffix, shift = 0, 1

// distinctCharacters is the characters of the pattern, each once, in order of first appearance.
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

// badCharacterTable says where each character occurs last in the pattern; -1 for a character it
// does not contain.
func badCharacterTable(pattern *algoviz.Text, alphabet string, t *algoviz.Tracer) *algoviz.Grid {
	var labels []string
	for k := 0; k < len(alphabet); k++ {
		labels = append(labels, alphabet[k:k+1])
	}
	labels = append(labels, "other")
	last := t.Table("last", []string{"last"}, labels)
	last.Set(0, len(alphabet), -1)
	for k := 0; k < pattern.Len(); k++ {
		ch := pattern.Get(k)
		last.Set(0, columnOf(alphabet, ch), k) // a later occurrence overwrites an earlier one
	}
	return last
}

// goodSuffixTable says how far the pattern may slide when the comparison fails at position j,
// after the part right of j matched.
//
// Row suffix holds, for each position i, the length of the longest stretch ending at i that is
// also a suffix of the pattern. Row shift is worked out from it.
func goodSuffixTable(pattern *algoviz.Text, t *algoviz.Tracer) *algoviz.Grid {
	m := pattern.Len()
	var labels []string
	s := pattern.String()
	for k := 0; k < len(s); k++ {
		labels = append(labels, s[k:k+1])
	}
	table := t.Table("good suffix", []string{"suffix", "shift"}, labels)
	table.Set(suffix, m-1, m)
	for i := m - 2; i >= 0; i-- {
		length := 0 // compared directly; it can be done in linear time, as for the Z algorithm
		for length <= i && pattern.Equal(i-length, pattern, m-1-length) {
			length++
		}
		table.Set(suffix, i, length)
	}

	// No other copy of the matched part: slide until the longest prefix of the pattern that is
	// also a suffix of it (a border) lines up with the end of the matched part, or past it all.
	j := 0
	for border := m - 1; border >= 0; border-- {
		if border == 0 || table.Get(suffix, border-1) == border {
			for j < m-border { // the matched part, m - 1 - j characters, is at least as long as the border
				table.Set(shift, j, m-border)
				j++
			}
		}
	}

	// Another copy of the matched suffix ends at i: slide it under the text that matched.
	// Copies nearer the end come later and give smaller shifts, so they win.
	for i := 0; i < m-1; i++ {
		length := table.Get(suffix, i)
		table.Set(shift, m-1-length, m-1-i)
	}
	return table
}

// findAll returns every position of the text at which the pattern occurs.
func findAll(text, pattern *algoviz.Text, alphabet string, last, good *algoviz.Grid, t *algoviz.Tracer) []int {
	n := text.Len()
	m := pattern.Len()
	var found []string
	var positions []int
	start := 0
	for start+m <= n {
		pattern.Align(text, start)
		j := m - 1
		for j >= 0 && text.Equal(start+j, pattern, j) { // right to left
			j--
		}
		if j < 0 {
			positions = append(positions, start)
			found = append(found, strconv.Itoa(start))
			for i := start; i < start+m; i++ {
				text.Mark(i, "done")
			}
			t.Set("matches", strings.Join(found, ", "))
			start += good.Get(shift, 0)
			continue
		}
		// The text character that failed: line it up with its last occurrence in the pattern.
		ch := text.Get(start + j)
		badShift := j - last.Get(0, columnOf(alphabet, ch)) // zero or negative if that occurrence is to the right
		goodShift := good.Get(shift, j)
		t.Set("bad character", badShift)
		t.Set("good suffix", goodShift)
		start += max(badShift, goodShift)
	}
	return positions
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	pattern := t.Text("pattern", input.Get("pattern").Str())
	alphabet := distinctCharacters(pattern)
	last := badCharacterTable(pattern, alphabet, t)
	good := goodSuffixTable(pattern, t)
	found := findAll(text, pattern, alphabet, last, good, t)
	if len(found) == 0 {
		t.Note("The pattern does not occur in the text")
	}
}
