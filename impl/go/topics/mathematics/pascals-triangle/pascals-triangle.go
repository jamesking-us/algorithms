// Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the
// sum of the two above it.
package pascalstriangle

import (
	"strconv"
	"strings"

	"algoviz"
)

func labels(count int) []string {
	var labels []string
	for k := 0; k < count; k++ {
		labels = append(labels, strconv.Itoa(k))
	}
	return labels
}

// build fills a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the
// ways to choose k of n. rows must be at most 32, so that every entry is below 2^31.
func build(rows int, t *algoviz.Tracer) *algoviz.Grid {
	triangle := t.Table("triangle", labels(rows), labels(rows))
	for n := 0; n < rows; n++ {
		triangle.Set(n, 0, 1) // one way to choose nothing
		for k := 1; k < n; k++ {
			// Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
			left := triangle.Get(n-1, k-1)
			right := triangle.Get(n-1, k)
			triangle.Set(n, k, left+right)
		}
		if n > 0 {
			triangle.Set(n, n, 1) // one way to choose everything
		}
	}
	return triangle
}

// rowSums adds up each row into a table beside the triangle: row n sums to 2^n.
func rowSums(triangle *algoviz.Grid, t *algoviz.Tracer) []int {
	rows := triangle.Rows()
	sums := t.Table("row sums", labels(rows), []string{"sum"})
	var totals []int
	for n := 0; n < rows; n++ {
		total := 0
		for k := 0; k <= n; k++ {
			total += triangle.Get(n, k)
		}
		sums.Set(n, 0, total)
		totals = append(totals, total)
	}
	t.Note("Every row sums to a power of two: row " + strconv.Itoa(rows-1) + " gives " + strconv.Itoa(totals[len(totals)-1]) +
		", the number of subsets of " + strconv.Itoa(rows-1) + " things")
	return totals
}

// hockeyStick adds column `column` from its first entry down to row `last`; the total is the entry
// below and to the right.
func hockeyStick(triangle *algoviz.Grid, column, last int, t *algoviz.Tracer) int {
	total := 0
	for n := column; n <= last; n++ {
		triangle.Mark(n, column, "path")
		total += triangle.Get(n, column)
		t.Set("total", total)
	}
	triangle.Mark(last+1, column+1, "target")
	below := triangle.Get(last+1, column+1)
	t.Note("C(" + strconv.Itoa(column) + ", " + strconv.Itoa(column) + ") + … + C(" + strconv.Itoa(last) + ", " +
		strconv.Itoa(column) + ") = " + strconv.Itoa(total) + " = C(" + strconv.Itoa(last+1) + ", " +
		strconv.Itoa(column+1) + "): the hockey stick")
	return below
}

// shallowDiagonals adds the entries on each shallow diagonal, n + k = d, going up and to the right:
// the totals are Fibonacci numbers.
func shallowDiagonals(triangle *algoviz.Grid, t *algoviz.Tracer) []int {
	rows := triangle.Rows()
	sums := t.Table("diagonal sums", labels(rows), []string{"sum"})
	var totals []int
	for d := 0; d < rows; d++ {
		total := 0
		for k := 0; k <= d/2; k++ { // row d - k, column k: below the end of the row while k <= d - k
			triangle.Mark(d-k, k, "active")
			total += triangle.Get(d-k, k)
		}
		sums.Set(d, 0, total)
		totals = append(totals, total)
		for k := 0; k <= d/2; k++ {
			triangle.Mark(d-k, k, "idle")
		}
	}
	var texts []string
	for _, total := range totals {
		texts = append(texts, strconv.Itoa(total))
	}
	t.Note("Each diagonal sum is the sum of the two before it: " + strings.Join(texts, ", "))
	return totals
}

// oddEntries marks the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle.
func oddEntries(triangle *algoviz.Grid, t *algoviz.Tracer) int {
	count := 0
	for n := 0; n < triangle.Rows(); n++ {
		for k := 0; k <= n; k++ {
			if triangle.Value(n, k)%2 == 1 { // every entry was just written: look without reading it again
				triangle.Mark(n, k, "done")
				count++
			}
		}
	}
	t.Note(strconv.Itoa(count) + " of the entries are odd: modulo 2, each row is the one above added to itself shifted by one")
	return count
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	triangle := build(input.Get("rows").Int(), t)
	switch input.Get("show").Str() {
	case "row-sums":
		rowSums(triangle, t)
	case "hockey-stick":
		hockeyStick(triangle, input.Get("column").Int(), input.Get("last").Int(), t)
	case "diagonals":
		shallowDiagonals(triangle, t)
	default:
		oddEntries(triangle, t)
	}
}
