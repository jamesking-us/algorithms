// Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree.
package rabinkarp

import (
	"strconv"
	"strings"

	"algoviz"
)

// base: a string is read as a number with one base-256 digit per character.
const base = 256

// modulus is a small prime: the hashes stay readable, and now and then two strings share one.
const modulus = 101

// joined writes the positions separated by commas.
func joined(found []int) string {
	parts := make([]string, len(found))
	for k, position := range found {
		parts[k] = strconv.Itoa(position)
	}
	return strings.Join(parts, ", ")
}

// hashOf reads the first length characters as a number in base `base`, modulo `modulus`.
func hashOf(s *algoviz.Text, length int) int {
	value := 0
	for k := 0; k < length; k++ {
		value = (value*base + int(s.Get(k))) % modulus
	}
	return value
}

// findAll gives every position of the text at which the pattern occurs.
func findAll(text, pattern *algoviz.Text, t *algoviz.Tracer) []int {
	n := text.Len()
	m := pattern.Len()
	var found []int
	if m > n {
		return found
	}
	high := 1 // the weight of a window's first character: base^(m-1) mod modulus
	for k := 0; k < m-1; k++ {
		high = high * base % modulus
	}
	target := hashOf(pattern, m)
	t.Set("pattern hash", target)
	window := hashOf(text, m)
	spurious := 0
	for start := 0; start+m <= n; start++ {
		text.Range("window", start, start+m-1)
		t.Set("window hash", window)
		if window == target {
			// Equal hashes only say that the strings may be equal: compare them.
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
			} else {
				spurious++
				t.Set("spurious hits", spurious)
			}
		}
		if start+m < n {
			// Roll the hash: take out the character that leaves the window, bring in the next one.
			leaving := int(text.Get(start))
			entering := int(text.Get(start + m))
			window = (window + modulus - leaving*high%modulus) % modulus
			window = (window*base + entering) % modulus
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
