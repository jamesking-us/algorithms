// Z algorithm: for every position of a string, how far the text from there on agrees with the string's start.
package zalgorithm

import (
	"strconv"
	"strings"

	"algoviz"
)

// separator must occur in neither the pattern nor the text.
const separator = "$"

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

// zArray fills z[i], the length of the longest stretch starting at i that is also a prefix of s.
//
// z[0] is left empty: the whole string agrees with itself and that says nothing.
func zArray(s *algoviz.Text, t *algoviz.Tracer) *algoviz.Grid {
	n := s.Len()
	z := t.Table("z", []string{"z"}, characters(s.String()))
	left := 0  // the Z-box s[left..right] is a copy of the prefix s[0..right-left],
	right := 0 // and of all such copies found so far it is the one that reaches furthest right
	for i := 1; i < n; i++ {
		s.Pointer("i", i)
		length := 0
		if i <= right {
			// Inside the box, position i looks like position i - left of the prefix.
			mirrored := z.Get(0, i-left)
			if mirrored < right-i+1 {
				z.Set(0, i, mirrored) // that stretch ends inside the box: nothing to compare
				continue
			}
			length = right - i + 1 // it reaches the end of the box: carry on from there
		}
		for i+length < n && s.Equal(length, s, i+length) {
			length++
		}
		z.Set(0, i, length)
		if length > 0 && i+length-1 > right {
			left = i
			right = i + length - 1
			s.Range("box", left, right)
			s.Range("prefix", 0, right-left)
		}
	}
	return z
}

// findAll gives every position of the text at which the pattern occurs.
func findAll(text, pattern string, t *algoviz.Tracer) []int {
	m := len(pattern)
	s := t.Text("string", pattern+separator+text)
	z := zArray(s, t)
	var found []int
	for i := m + 1; i < s.Len(); i++ {
		if z.Value(0, i) == m { // the whole pattern is repeated here
			found = append(found, i-m-1)
			for k := i; k < i+m; k++ {
				s.Mark(k, "done")
			}
			t.Set("matches", joined(found))
		}
	}
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	text := input.Get("text").Str()
	if input.Has("pattern") {
		found := findAll(text, input.Get("pattern").Str(), t)
		if len(found) == 0 {
			t.Note("The pattern does not occur in the text")
		}
	} else {
		zArray(t.Text("string", text), t)
	}
}
