// Shortest common supersequence: the shortest string that contains two strings as subsequences.
package shortestcommonsupersequence

import "algoviz"

// labels gives one label per row or column: each character, then an empty one for the empty suffix.
func labels(s string) []string {
	var out []string
	for i := 0; i < len(s); i++ {
		out = append(out, s[i:i+1])
	}
	out = append(out, "")
	return out
}

// solve returns a shortest string that has both a and b as subsequences.
//
// Characters the two share in a longest common subsequence are written once; every other
// character is written on its own. So the answer is len(a) + len(b) - LCS characters long.
func solve(a, b string, t *algoviz.Tracer) string {
	n, m := len(a), len(b)
	// lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
	// column stand for an empty suffix.
	lcs := t.Table("lcs", labels(a), labels(b))
	for r := 0; r <= n; r++ {
		lcs.Set(r, m, 0)
	}
	for c := 0; c < m; c++ {
		lcs.Set(n, c, 0)
	}
	for r := n - 1; r >= 0; r-- {
		for c := m - 1; c >= 0; c-- {
			if a[r] == b[c] {
				diagonal := lcs.Get(r+1, c+1)
				lcs.Set(r, c, diagonal+1)
			} else {
				below := lcs.Get(r+1, c)
				right := lcs.Get(r, c+1)
				lcs.Set(r, c, max(below, right))
			}
		}
	}
	t.Set("lcs", lcs.Value(0, 0))

	// Walk forward from the top-left corner, writing the supersequence as we go.
	first := t.Text("a", a)
	second := t.Text("b", b)
	out := t.Text("result", "")
	i, j := 0, 0
	for i < n || j < m {
		lcs.Mark(i, j, "path")
		if i < n && j < m && a[i] == b[j] {
			out.Append(a[i : i+1]) // a shared character, written once for both
			out.Mark(out.Len()-1, "path")
			first.Mark(i, "path")
			second.Mark(j, "path")
			i++
			j++
		} else if j == m || (i < n && lcs.Value(i+1, j) >= lcs.Value(i, j+1)) {
			out.Append(a[i : i+1]) // a[i] is not in the common part that is left: write it alone
			first.Mark(i, "visited")
			i++
		} else {
			out.Append(b[j : j+1])
			second.Mark(j, "visited")
			j++
		}
	}
	lcs.Mark(n, m, "path")
	t.Set("length", out.Len())
	return out.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("a").Str(), input.Get("b").Str(), t)
}
