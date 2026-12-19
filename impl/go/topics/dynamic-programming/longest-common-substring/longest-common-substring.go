// Longest common substring: the longest run of characters that appears, unbroken, in both strings.
package longestcommonsubstring

import "algoviz"

// labels gives one label per row or column: an empty one for the empty prefix, then each character.
func labels(s string) []string {
	out := []string{""}
	for i := 0; i < len(s); i++ {
		out = append(out, s[i:i+1])
	}
	return out
}

// solve returns a longest string that is a substring of both a and b; the first found if several tie.
func solve(a, b string, t *algoviz.Tracer) string {
	dp := t.Table("dp", labels(a), labels(b)) // dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
	for i := 0; i <= len(a); i++ {
		dp.Set(i, 0, 0) // an empty prefix ends no run
	}
	for j := 1; j <= len(b); j++ {
		dp.Set(0, j, 0)
	}

	best := 0
	bestI := 0
	bestJ := 0
	for i := 1; i <= len(a); i++ {
		for j := 1; j <= len(b); j++ {
			if a[i-1] == b[j-1] {
				diagonal := dp.Get(i-1, j-1)
				dp.Set(i, j, diagonal+1) // the run ending one step back grows by this character
				if diagonal+1 > best {
					if best > 0 {
						dp.Mark(bestI, bestJ, "idle")
					}
					best = diagonal + 1
					bestI = i
					bestJ = j
					dp.Mark(i, j, "target")
					t.Set("longest", best)
				}
			} else {
				dp.Set(i, j, 0) // a mismatch breaks every run here
			}
		}
	}

	if best == 0 {
		t.Note("The strings share no character, so the longest common substring is empty")
	}
	// The run is the diagonal that ends at the best cell.
	for k := 0; k < best; k++ {
		dp.Mark(bestI-k, bestJ-k, "path")
	}
	answer := a[bestI-best : bestI]
	t.Set("answer", answer)
	return answer
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("a").Str(), input.Get("b").Str(), t)
}
