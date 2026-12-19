// Edit distance (Levenshtein): the fewest single-character edits that turn one string into another.
package editdistance

import (
	"slices"

	"algoviz"
)

const gap = '-'

// labels gives one label per row or column: an empty one for the empty prefix, then each character.
func labels(s string) []string {
	out := []string{""}
	for i := 0; i < len(s); i++ {
		out = append(out, s[i:i+1])
	}
	return out
}

// editDistance lines a up with b using the fewest edits and returns both strings, padded with
// '-' at the gaps.
//
// A column holding two equal characters is a match and costs nothing. Two different characters
// are a replacement, a gap under a character is a deletion, and a gap above a character is an
// insertion.
func editDistance(a, b string, t *algoviz.Tracer) (string, string) {
	n, m := len(a), len(b)
	dp := t.Table("dp", labels(a), labels(b))
	for i := 0; i <= n; i++ {
		dp.Set(i, 0, i) // delete all i characters
	}
	for j := 1; j <= m; j++ {
		dp.Set(0, j, j) // insert all j characters
	}

	for i := 1; i <= n; i++ {
		for j := 1; j <= m; j++ {
			if a[i-1] == b[j-1] {
				diagonal := dp.Get(i-1, j-1)
				dp.Set(i, j, diagonal) // the characters match: no edit
			} else {
				diagonal := dp.Get(i-1, j-1) // replace
				above := dp.Get(i-1, j)      // delete
				left := dp.Get(i, j-1)       // insert
				dp.Set(i, j, 1+min(diagonal, above, left))
			}
		}
	}
	t.Set("distance", dp.Value(n, m))

	// Walk back from the corner. Each step that costs an edit is on the path.
	var top, bottom []byte
	i, j := n, m
	for i > 0 || j > 0 {
		if i > 0 && j > 0 && a[i-1] == b[j-1] {
			dp.Mark(i, j, "visited") // match: keep the character
			top = append(top, a[i-1])
			bottom = append(bottom, b[j-1])
			i--
			j--
		} else if i > 0 && j > 0 && dp.Value(i, j) == dp.Value(i-1, j-1)+1 {
			dp.Mark(i, j, "path") // replace a[i-1] with b[j-1]
			top = append(top, a[i-1])
			bottom = append(bottom, b[j-1])
			i--
			j--
		} else if i > 0 && dp.Value(i, j) == dp.Value(i-1, j)+1 {
			dp.Mark(i, j, "path") // delete a[i-1]
			top = append(top, a[i-1])
			bottom = append(bottom, gap)
			i--
		} else {
			dp.Mark(i, j, "path") // insert b[j-1]
			top = append(top, gap)
			bottom = append(bottom, b[j-1])
			j--
		}
	}
	slices.Reverse(top)
	slices.Reverse(bottom)
	return string(top), string(bottom)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	editDistance(input.Get("a").Str(), input.Get("b").Str(), t)
}
