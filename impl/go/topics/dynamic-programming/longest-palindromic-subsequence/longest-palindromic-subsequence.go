// Longest palindromic subsequence: fill a table of answers for every substring, shortest first.
package longestpalindromicsubsequence

import (
	"slices"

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

// solve returns a longest subsequence of s that reads the same forwards and backwards.
func solve(s string, t *algoviz.Tracer) string {
	n := len(s)
	text := t.Text("text", s)
	dp := t.Table("dp", labels(s), labels(s)) // dp[i][j]: the longest palindromic subsequence of s[i..j]
	for i := 0; i < n; i++ {
		dp.Set(i, i, 1) // one character is a palindrome on its own
	}

	for length := 2; length <= n; length++ {
		t.Set("length", length)
		for i := 0; i+length <= n; i++ {
			j := i + length - 1
			text.Range("window", i, j)
			if text.Equal(i, text, j) {
				if length == 2 {
					dp.Set(i, j, 2) // two equal characters with nothing between them
				} else {
					inside := dp.Get(i+1, j-1)
					dp.Set(i, j, inside+2) // the two ends wrap the best palindrome inside
				}
			} else {
				below := dp.Get(i+1, j) // leave out the first character
				left := dp.Get(i, j-1)  // leave out the last character
				dp.Set(i, j, max(below, left))
			}
		}
	}
	text.Range("window", 1, 0)
	if n == 0 {
		return ""
	}
	t.Set("longest", dp.Value(0, n-1))

	// Walk back from the top right corner: matching ends are kept, other characters dropped.
	var front []byte
	middle := ""
	i := 0
	j := n - 1
	for i <= j {
		if i == j {
			dp.Mark(i, j, "path")
			text.Mark(i, "path")
			middle = s[i : i+1]
			break
		}
		if s[i] == s[j] {
			dp.Mark(i, j, "path")
			text.Mark(i, "path")
			text.Mark(j, "path")
			front = append(front, s[i])
			i++
			j--
		} else if dp.Value(i+1, j) >= dp.Value(i, j-1) {
			dp.Mark(i, j, "visited")
			text.Mark(i, "rejected")
			i++
		} else {
			dp.Mark(i, j, "visited")
			text.Mark(j, "rejected")
			j--
		}
	}
	half := string(front)
	back := slices.Clone(front)
	slices.Reverse(back)
	answer := half + middle + string(back)
	t.Set("answer", answer)
	return answer
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("text").Str(), t)
}
