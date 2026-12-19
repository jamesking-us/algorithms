// Naive pattern matching: try the pattern at every position of the text, one after another.
package naivepatternmatching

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

// findAll gives every position of the text at which the pattern occurs.
func findAll(text, pattern *algoviz.Text, t *algoviz.Tracer) []int {
	n := text.Len()
	m := pattern.Len()
	var found []int
	for start := 0; start+m <= n; start++ {
		pattern.Align(text, start)
		matched := 0
		for matched < m && text.Equal(start+matched, pattern, matched) {
			matched++
		}
		if matched == m {
			found = append(found, start)
			for i := start; i < start+m; i++ {
				text.Mark(i, "done")
			}
			t.Set("matches", joined(found))
		}
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := t.Text("text", input.Get("text").Str())
	pattern := t.Text("pattern", input.Get("pattern").Str())
	found := findAll(text, pattern, t)
	if len(found) == 0 {
		t.Note("The pattern does not occur in the text")
	}
}
