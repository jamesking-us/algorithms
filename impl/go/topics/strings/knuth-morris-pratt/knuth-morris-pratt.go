// Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text.
package knuthmorrispratt

import (
	"strconv"
	"strings"

	"algoviz"
)

// characters gives one column label per character.
func characters(s string) []string {
	var labels []string
	for i := 0; i < len(s); i++ {
		labels = append(labels, s[i:i+1])
	}
	return labels
}

// joined writes the positions separated by commas.
func joined(found []int) string {
	parts := make([]string, len(found))
	for k, position := range found {
		parts[k] = strconv.Itoa(position)
	}
	return strings.Join(parts, ", ")
}

// failureFunction gives, for every prefix of the pattern, the length of its longest border.
//
// A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
// border AB. Entry k of the table is about the prefix that ends at pattern[k].
func failureFunction(pattern *algoviz.Text, t *algoviz.Tracer) *algoviz.Grid {
	m := pattern.Len()
	failure := t.Table("failure", []string{"border"}, characters(pattern.String()))
	failure.Set(0, 0, 0) // one character has no proper prefix
	length := 0          // the border of pattern[0..k-1] that pattern[k] may extend
	k := 1
	for k < m {
		if pattern.Equal(k, pattern, length) {
			length++
			failure.Set(0, k, length)
			k++
			pattern.Range("prefix", 0, length-1)
			pattern.Range("suffix", k-length, k-1)
		} else if length > 0 {
			length = failure.Get(0, length-1) // try the next shorter border
			pattern.Range("prefix", 0, length-1)
			pattern.Range("suffix", k-length, k-1)
		} else {
			failure.Set(0, k, 0)
			k++
		}
	}
	if length > 0 {
		pattern.Range("prefix", 0, -1)
		pattern.Range("suffix", 0, -1)
	}
	return failure
}

// findAll gives every position of the text at which the pattern occurs.
func findAll(text, pattern *algoviz.Text, failure *algoviz.Grid, t *algoviz.Tracer) []int {
	n := text.Len()
	m := pattern.Len()
	var found []int
	i := 0 // the next character of the text to look at; it never moves back
	j := 0 // how many characters of the pattern match the text just before i
	text.Pointer("i", i)
	pattern.Pointer("j", j)
	for n-i >= m-j { // the rest of the pattern still fits in the rest of the text
		pattern.Align(text, i-j)
		for j < m && text.Equal(i, pattern, j) {
			i++
			j++
			text.Pointer("i", i)
			pattern.Pointer("j", j)
		}
		if j == m {
			found = append(found, i-m)
			for position := i - m; position < i; position++ {
				text.Mark(position, "done")
			}
			t.Set("matches", joined(found))
		}
		if j > 0 {
			j = failure.Get(0, j-1) // what matched ends with a border: keep that much
			pattern.Pointer("j", j)
		} else {
			i++ // not even the first character matched
			text.Pointer("i", i)
		}
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	pattern := t.Text("pattern", input.Get("pattern").Str())
	failure := failureFunction(pattern, t)
	found := findAll(text, pattern, failure, t)
	if len(found) == 0 {
		t.Note("The pattern does not occur in the text")
	}
}
