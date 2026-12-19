// Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways.
package palindromepartitioning

import (
	"slices"
	"strings"

	"algoviz"
)

// labels gives one label per character.
func labels(s string) []string {
	var out []string
	for i := 0; i < len(s); i++ {
		out = append(out, s[i:i+1])
	}
	return out
}

// solve returns the pieces of a split of s into palindromes that uses the fewest cuts.
func solve(s string, t *algoviz.Tracer) []string {
	n := len(s)
	text := t.Text("text", s)
	palindrome := t.Table("palindrome", labels(s), labels(s)) // palindrome[i][j]: 1 if s[i..j] is a palindrome
	cuts := t.Table("cuts", []string{"fewest"}, labels(s))    // cuts[j]: the fewest cuts that split s[0..j] into palindromes
	start := make([]int, n)                                   // where the last piece of that best split begins

	// A substring is a palindrome when its ends match and what lies between them is one.
	for length := 1; length <= n; length++ {
		for i := 0; i+length <= n; i++ {
			j := i + length - 1
			if !text.Equal(i, text, j) {
				palindrome.Set(i, j, 0)
			} else if length <= 2 {
				palindrome.Set(i, j, 1) // nothing lies between the ends
			} else {
				inside := palindrome.Get(i+1, j-1)
				palindrome.Set(i, j, inside)
			}
		}
	}

	// The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
	for j := 0; j < n; j++ {
		text.Range("piece", 0, j)
		whole := palindrome.Get(0, j)
		if whole == 1 {
			cuts.Set(0, j, 0) // the whole prefix is a palindrome: no cut needed
			continue
		}
		best := -1
		for i := 1; i <= j; i++ {
			text.Range("piece", i, j)
			if palindrome.Get(i, j) == 1 {
				before := cuts.Get(0, i-1)
				if best == -1 || before+1 < best {
					best = before + 1
					start[j] = i
				}
			}
		}
		cuts.Set(0, j, best)
	}
	text.Range("piece", 1, 0)
	var pieces []string
	if n == 0 {
		return pieces
	}
	t.Set("fewest cuts", cuts.Value(0, n-1))

	// Walk back: each step takes off the last piece of the best split.
	j := n - 1
	for j >= 0 {
		i := start[j]
		cuts.Mark(0, j, "path")
		palindrome.Mark(i, j, "path")
		pieces = append(pieces, s[i:j+1])
		j = i - 1
	}
	slices.Reverse(pieces)
	t.Set("pieces", strings.Join(pieces, " | "))
	return pieces
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("text").Str(), t)
}
