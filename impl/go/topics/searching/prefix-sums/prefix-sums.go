// Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1).
package prefixsums

import (
	"strconv"

	"algoviz"
)

// buildPrefix makes prefix[i] values[0] + ... + values[i-1]; prefix[0] is 0.
func buildPrefix(values, prefix *algoviz.Array) {
	prefix.Set(0, 0)
	for i := 0; i < values.Len(); i++ {
		value := values.Get(i)
		before := prefix.Get(i)
		prefix.Set(i+1, before+value)
	}
}

// rangeSum returns values[lo] + ... + values[hi], from two entries of the prefix array.
func rangeSum(values, prefix *algoviz.Array, t *algoviz.Tracer, lo, hi int) int {
	values.Range("query", lo, hi)
	prefix.Pointer("hi + 1", hi+1)
	prefix.Pointer("lo", lo)
	uptoHi := prefix.Get(hi + 1)
	beforeLo := prefix.Get(lo)
	total := uptoHi - beforeLo
	t.Set("sum", total)
	return total
}

// applyUpdates adds delta to values[lo .. hi] for each update {lo, hi, delta}, at O(1) per update.
func applyUpdates(values *algoviz.Array, t *algoviz.Tracer, updates [][]int) {
	n := values.Len()
	diff := t.Array("difference", make([]int, n+1))
	// diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
	previous := 0
	for i := 0; i < n; i++ {
		value := values.Get(i)
		diff.Set(i, value-previous)
		previous = value
	}
	for _, update := range updates {
		lo := update[0]
		hi := update[1]
		delta := update[2]
		t.Set("delta", delta)
		values.Range("update", lo, hi)
		start := diff.Get(lo)
		diff.Set(lo, start+delta) // from lo on, everything rises by delta
		stop := diff.Get(hi + 1)
		diff.Set(hi+1, stop-delta) // and from hi + 1 on it falls back
	}
	values.Range("update", 1, 0)
	// One pass of prefix sums turns the differences back into values.
	running := 0
	for i := 0; i < n; i++ {
		step := diff.Get(i)
		running += step
		values.Set(i, running)
	}
}

// buildPrefix2d makes prefix[r][c] the sum of the table's top-left r rows by c columns.
func buildPrefix2d(table, prefix *algoviz.Grid) {
	for r := 0; r <= table.Rows(); r++ {
		prefix.Set(r, 0, 0)
	}
	for c := 1; c <= table.Cols(); c++ {
		prefix.Set(0, c, 0)
	}
	for r := 1; r <= table.Rows(); r++ {
		for c := 1; c <= table.Cols(); c++ {
			cell := table.Get(r-1, c-1)
			above := prefix.Get(r-1, c)
			left := prefix.Get(r, c-1)
			corner := prefix.Get(r-1, c-1) // counted twice, in above and in left
			prefix.Set(r, c, cell+above+left-corner)
		}
	}
}

// rectangleSum returns the sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table.
func rectangleSum(table, prefix *algoviz.Grid, t *algoviz.Tracer, query []int) int {
	r1 := query[0]
	c1 := query[1]
	r2 := query[2]
	c2 := query[3]
	for r := r1; r <= r2; r++ {
		for c := c1; c <= c2; c++ {
			table.Mark(r, c, "frontier")
		}
	}
	whole := prefix.Get(r2+1, c2+1)
	prefix.Mark(r2+1, c2+1, "path")
	above := prefix.Get(r1, c2+1)
	prefix.Mark(r1, c2+1, "rejected")
	left := prefix.Get(r2+1, c1)
	prefix.Mark(r2+1, c1, "rejected")
	corner := prefix.Get(r1, c1)
	prefix.Mark(r1, c1, "path") // subtracted twice, so added back once
	total := whole - above - left + corner
	t.Set("sum", total)
	return total
}

func clearRectangle(table, prefix *algoviz.Grid, query []int) {
	r1 := query[0]
	c1 := query[1]
	r2 := query[2]
	c2 := query[3]
	for r := r1; r <= r2; r++ {
		for c := c1; c <= c2; c++ {
			table.Mark(r, c, "idle")
		}
	}
	prefix.Mark(r2+1, c2+1, "idle")
	prefix.Mark(r1, c2+1, "idle")
	prefix.Mark(r2+1, c1, "idle")
	prefix.Mark(r1, c1, "idle")
}

func numbered(count int) []string {
	labels := make([]string, 0, count)
	for i := 0; i < count; i++ {
		labels = append(labels, strconv.Itoa(i))
	}
	return labels
}

func rows(list algoviz.JSON) [][]int {
	var rows [][]int
	for _, row := range list.Items() {
		rows = append(rows, row.Ints())
	}
	return rows
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Has("values") {
		values := t.Array("values", input.Get("values").Ints())
		queries := rows(input.Get("queries"))
		if len(queries) > 0 {
			prefix := t.Array("prefix", make([]int, values.Len()+1))
			buildPrefix(values, prefix)
			for _, query := range queries {
				rangeSum(values, prefix, t, query[0], query[1])
			}
			values.Range("query", 1, 0)
		}
		updates := rows(input.Get("updates"))
		if len(updates) > 0 {
			applyUpdates(values, t, updates)
		}
	}
	if input.Has("table") {
		table := t.Grid("table", input.Get("table"))
		prefixTable := t.Table("prefix", numbered(table.Rows()+1), numbered(table.Cols()+1))
		buildPrefix2d(table, prefixTable)
		rectangles := rows(input.Get("rectangles"))
		for i := range rectangles {
			if i > 0 {
				clearRectangle(table, prefixTable, rectangles[i-1])
			}
			rectangleSum(table, prefixTable, t, rectangles[i])
		}
	}
}
