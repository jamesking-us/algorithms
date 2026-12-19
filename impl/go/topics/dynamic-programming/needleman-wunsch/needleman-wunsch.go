// Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores.
package needlemanwunsch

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

// align lines up all of a with all of b for the highest score, and returns the two strings
// lined up column by column, padded with '-' at the gaps.
//
// A column of two equal characters scores match, two different ones mismatch, and a character
// against a gap scores gap (usually negative).
func align(a, b string, match, mismatch, gap int, t *algoviz.Tracer) (string, string) {
	n, m := len(a), len(b)
	score := t.Table("score", labels(a), labels(b))
	for r := 0; r <= n; r++ {
		score.Set(r, 0, r*gap) // the first r characters of a, all against gaps
	}
	for c := 1; c <= m; c++ {
		score.Set(0, c, c*gap)
	}

	for r := 1; r <= n; r++ {
		for c := 1; c <= m; c++ {
			column := pair(a[r-1], b[c-1], match, mismatch)
			diagonal := score.Get(r-1, c-1) // a[r - 1] against b[c - 1]
			above := score.Get(r-1, c)      // a[r - 1] against a gap
			left := score.Get(r, c-1)       // b[c - 1] against a gap
			score.Set(r, c, max(diagonal+column, max(above+gap, left+gap)))
		}
	}
	t.Set("score", score.Value(n, m))

	// Walk back from the corner, each time to a neighbour the score came from.
	var top, bottom []byte
	i, j := n, m
	score.Mark(i, j, "path")
	for i > 0 || j > 0 {
		here := score.Value(i, j)
		if i > 0 && j > 0 &&
			here == score.Value(i-1, j-1)+pair(a[i-1], b[j-1], match, mismatch) {
			top = append(top, a[i-1])
			bottom = append(bottom, b[j-1])
			i--
			j--
		} else if i > 0 && here == score.Value(i-1, j)+gap {
			top = append(top, a[i-1])
			bottom = append(bottom, gapChar)
			i--
		} else {
			top = append(top, gapChar)
			bottom = append(bottom, b[j-1])
			j--
		}
		score.Mark(i, j, "path")
	}
	slices.Reverse(top)
	slices.Reverse(bottom)

	// Show the alignment, one string above the other.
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
