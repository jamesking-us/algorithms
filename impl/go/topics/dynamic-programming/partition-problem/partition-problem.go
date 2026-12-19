// Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total.
package partitionproblem

import (
	"strconv"

	"algoviz"
)

// partition puts every value in first or second so that both add up to the same. It returns false
// if that cannot be done.
func partition(values *algoviz.Array, first, second *algoviz.List[int], t *algoviz.Tracer) bool {
	n := values.Len()
	total := 0
	for i := 0; i < n; i++ {
		total += values.Get(i)
	}
	t.Set("total", total)
	if total%2 == 1 {
		t.Note("The total " + strconv.Itoa(total) + " is odd: no two groups of whole numbers can have equal sums")
		return false
	}
	half := total / 2
	t.Set("half", half)

	// reach[i][s] is 1 if some of the first i values add up to exactly s.
	rowLabels := []string{"none"}
	var colLabels []string
	for i := 0; i < n; i++ {
		rowLabels = append(rowLabels, strconv.Itoa(values.Peek(i)))
	}
	for s := 0; s <= half; s++ {
		colLabels = append(colLabels, strconv.Itoa(s))
	}
	reach := t.Table("reach", rowLabels, colLabels)
	reach.Set(0, 0, 1) // no values add up to 0
	for s := 1; s <= half; s++ {
		reach.Set(0, s, 0)
	}
	for i := 1; i <= n; i++ {
		value := values.Peek(i - 1)
		values.Pointer("i", i-1)
		for s := 0; s <= half; s++ {
			reachable := reach.Get(i-1, s) // leave the value out
			if reachable == 0 && value <= s {
				reachable = reach.Get(i-1, s-value) // put the value in
			}
			reach.Set(i, s, reachable)
		}
	}
	values.Pointer("i", -1)

	if reach.Value(n, half) == 0 {
		t.Note("No group of the values adds up to " + strconv.Itoa(half))
		return false
	}

	// Walk back from the corner. Where the cell above also holds 1, the value was not needed.
	s := half
	for i := n; i > 0; i-- {
		if reach.Value(i-1, s) == 1 {
			reach.Mark(i, s, "visited")
			values.Mark(i-1, "visited")
			second.Append(values.Peek(i - 1))
		} else {
			reach.Mark(i, s, "path")
			values.Mark(i-1, "path")
			first.Append(values.Peek(i - 1))
			s -= values.Peek(i - 1)
		}
	}
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	values := t.Array("values", input.Get("values").Ints())
	first := t.List("first group")
	second := t.List("second group")
	partition(values, first, second, t)
}
