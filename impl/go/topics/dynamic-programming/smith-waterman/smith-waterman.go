// Smith-Waterman: the best local alignment, the pair of stretches of two strings that line up best.
package smithwaterman

import (
	"slices"

	"algoviz"
)

const gapChar = '-'

// labels gives one label per row or column: an empty one for the empty prefix, then each character.
func labels(s string) []string {
	out := []string{""}
	for i := 0; i < len(s); i++ {
		out = append(out, s[i:i+1])
	}
	return out
}

// pair is the score of a column that holds the characters x and y.
func pair(x, y byte, match, mismatch int) int {
	if x == y {
		return match
	}
	return mismatch
}

// align finds a stretch of a and a stretch of b that line up for the highest score, and returns
// them lined up column by column, padded with '-' at the gaps; both are empty if no column scores
// above zero.
//
// A column of two equal characters scores match (positive), two different ones mismatch, and a
// character against a gap scores gap (both negative).
func align(a, b string, match, mismatch, gap int, t *algoviz.Tracer) (string, string) {
	n, m := len(a), len(b)
	score := t.Table("score", labels(a), labels(b))
	for r := 0; r <= n; r++ {
		score.Set(r, 0, 0) // an alignment may start anywhere, so nothing comes before it
	}
	for c := 1; c <= m; c++ {
		score.Set(0, c, 0)
	}

	best, bestRow, bestCol := 0, 0, 0
	t.Set("best", best) // an empty alignment scores zero
	for r := 1; r <= n; r++ {
		for c := 1; c <= m; c++ {
			column := pair(a[r-1], b[c-1], match, mismatch)
			diagonal := score.Get(r-1, c-1)
			above := score.Get(r-1, c)
			left := score.Get(r, c-1)
			// 0: start afresh after this cell
			value := max(max(0, diagonal+column), max(above+gap, left+gap))
			score.Set(r, c, value)
			if value > best {
				if best > 0 {
					score.Mark(bestRow, bestCol, "idle")
				}
				best = value
				bestRow = r
				bestCol = c
				score.Mark(r, c, "target")
				t.Set("best", best)
			}
		}
	}

	// Walk back from the best cell until the score falls to zero: that is where the alignment starts.
	var top, bottom []byte
	i, j := bestRow, bestCol
	for score.Value(i, j) > 0 {
		score.Mark(i, j, "path")
		here := score.Value(i, j)
		if here == score.Value(i-1, j-1)+pair(a[i-1], b[j-1], match, mismatch) {
			top = append(top, a[i-1])
			bottom = append(bottom, b[j-1])
			i--
			j--
		} else if here == score.Value(i-1, j)+gap {
			top = append(top, a[i-1])
			bottom = append(bottom, gapChar)
			i--
		} else {
			top = append(top, gapChar)
			bottom = append(bottom, b[j-1])
			j--
		}
	}
	slices.Reverse(top)
	slices.Reverse(bottom)

	// Show the alignment, one stretch above the other.
	upper := t.Text("aligned a", string(top))
	lower := t.Text("aligned b", string(bottom))
	lower.Align(upper, 0)
	for k := 0; k < len(top); k++ {
		if top[k] == bottom[k] {
			upper.Mark(k, "done")
			lower.Mark(k, "done")
		} else if top[k] != gapChar && bottom[k] != gapChar {
			upper.Mark(k, "rejected")
			lower.Mark(k, "rejected")
		}
	}
	return string(top), string(bottom)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Match")
	t.Legend("rejected", "Mismatch")
	align(input.Get("a").Str(), input.Get("b").Str(), input.Get("match").Int(),
		input.Get("mismatch").Int(), input.Get("gap").Int(), t)
}
