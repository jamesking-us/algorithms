// Longest common subsequence: fill a table of answers for every pair of prefixes.
package longestcommonsubsequence

import (
	"slices"

	"algoviz"
)

// labels gives one label per row or column: an empty one for the empty prefix, then each character.
func labels(s string) []string {
	out := []string{""}
	for i := 0; i < len(s); i++ {
		out = append(out, s[i:i+1])
	}
	return out
}

// solve returns a longest string that is a subsequence of both a and b.
func solve(a, b string, t *algoviz.Tracer) string {
	dp := t.Table("dp", labels(a), labels(b))
	for r := 0; r <= len(a); r++ {
		dp.Set(r, 0, 0) // an empty prefix shares nothing
	}
	for c := 1; c <= len(b); c++ {
		dp.Set(0, c, 0)
	}

	for r := 1; r <= len(a); r++ {
		for c := 1; c <= len(b); c++ {
			if a[r-1] == b[c-1] {
				diagonal := dp.Get(r-1, c-1)
				dp.Set(r, c, diagonal+1)
			} else {
				above := dp.Get(r-1, c)
				left := dp.Get(r, c-1)
				dp.Set(r, c, max(above, left))
			}
		}
	}

	// Walk back from the corner to read off one answer.
	var result []byte
	i := len(a)
	j := len(b)
	for i > 0 && j > 0 {
		if a[i-1] == b[j-1] {
			dp.Mark(i, j, "path")
			result = append(result, a[i-1])
			i--
			j--
		} else if dp.Value(i-1, j) >= dp.Value(i, j-1) {
			dp.Mark(i, j, "visited")
			i--
		} else {
			dp.Mark(i, j, "visited")
			j--
		}
	}
	slices.Reverse(result)
	answer := string(result)
	t.Set("answer", answer)
	return answer
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("a").Str(), input.Get("b").Str(), t)
}
