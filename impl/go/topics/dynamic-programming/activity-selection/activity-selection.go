// Activity selection: fit the most activities into one room by always taking the one that finishes first.
package activityselection

import (
	"cmp"
	"slices"

	"algoviz"
)

const start, finish = 0, 1 // the columns of the table

// name names activities A, B, C, ... in input order.
func name(k int) string {
	return string(rune('A' + k))
}

// selectActivities returns the indices of a largest set of activities of which no two overlap.
// Every activity finishes after it starts. One may start at the moment another finishes.
func selectActivities(starts, finishes []int, t *algoviz.Tracer) []int {
	n := len(starts)
	var order []int
	for k := 0; k < n; k++ {
		order = append(order, k)
	}
	// Earliest finish first; ties stay in input order, because SortStableFunc is a stable sort.
	slices.SortStableFunc(order, func(x, y int) int { return cmp.Compare(finishes[x], finishes[y]) })
	var names []string
	for _, k := range order {
		names = append(names, name(k))
	}
	table := t.Table("activities", names, []string{"from", "to"})
	for row := 0; row < n; row++ {
		table.Set(row, start, starts[order[row]])
		table.Set(row, finish, finishes[order[row]])
	}

	var chosen []int
	freeFrom := 0 // when the last chosen activity finishes
	for row := 0; row < n; row++ {
		begin := table.Get(row, start)
		if len(chosen) == 0 || begin >= freeFrom {
			chosen = append(chosen, order[row])
			freeFrom = table.Get(row, finish)
			t.Set("free from", freeFrom)
			table.Mark(row, start, "path")
			table.Mark(row, finish, "path")
		} else {
			table.Mark(row, start, "rejected") // it starts before the room is free
			table.Mark(row, finish, "rejected")
		}
	}
	t.Set("chosen", len(chosen))
	return chosen
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	selectActivities(input.Get("starts").Ints(), input.Get("finishes").Ints(), t)
}
