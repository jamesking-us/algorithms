// Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs.
package catalannumbers

import (
	"strconv"

	"algoviz"
)

// bracketSequences lists every sequence of matching brackets with this many pairs, written as
// "(" inside ")" after. They come grouped by how many pairs the first bracket encloses, as in the
// recurrence.
func bracketSequences(pairs int) []string {
	var found []string
	if pairs == 0 {
		found = append(found, "")
		return found
	}
	for inside := 0; inside < pairs; inside++ {
		for _, a := range bracketSequences(inside) {
			for _, b := range bracketSequences(pairs - 1 - inside) {
				found = append(found, "("+a+")"+b)
			}
		}
	}
	return found
}

// solve returns C(n), the number of sequences of n matching bracket pairs, and lists the sequences
// of `listed` pairs.
func solve(n, listed int, t *algoviz.Tracer) int {
	var sizes []string
	for m := 0; m <= n; m++ {
		sizes = append(sizes, strconv.Itoa(m))
	}
	numbers := t.Table("catalan", []string{"C"}, sizes) // catalan[m]: C(m)
	var pairLabels []string
	for m := 1; m <= n; m++ {
		if m == 1 {
			pairLabels = append(pairLabels, "1 pair")
		} else {
			pairLabels = append(pairLabels, strconv.Itoa(m)+" pairs")
		}
	}
	terms := t.Table("terms", pairLabels, sizes[:n])
	// terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
	numbers.Set(0, 0, 1) // one sequence with no brackets: the empty one

	for m := 1; m <= n; m++ {
		total := 0
		for i := 0; i < m; i++ {
			inside := numbers.Get(0, i)    // what the first bracket encloses
			after := numbers.Get(0, m-1-i) // what follows it
			terms.Set(m-1, i, inside*after)
			total += inside * after
		}
		numbers.Set(0, m, total)
	}
	t.Set("C("+strconv.Itoa(n)+")", numbers.Value(0, n))

	// Write out the sequences of `listed` pairs, one group of the recurrence at a time.
	for pairsInside := 0; pairsInside < listed; pairsInside++ {
		pairsAfter := listed - 1 - pairsInside
		group := t.Text("("+strconv.Itoa(pairsInside)+")"+strconv.Itoa(pairsAfter), "") // named after its shape: ( inside ) after
		terms.Mark(listed-1, pairsInside, "active")
		for _, a := range bracketSequences(pairsInside) {
			for _, b := range bracketSequences(pairsAfter) {
				separator := " "
				if group.Len() == 0 {
					separator = ""
				}
				group.Append(separator + "(" + a + ")" + b)
			}
		}
		terms.Mark(listed-1, pairsInside, "done")
	}
	return numbers.Value(0, n)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("n").Int(), input.Get("list").Int(), t)
}
