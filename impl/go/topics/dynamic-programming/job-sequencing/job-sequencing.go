// Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows.
package jobsequencing

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

const deadlineCol, profitCol, slotCol = 0, 1, 2 // the columns of the jobs table

// name names jobs A, B, C, ... in input order.
func name(k int) string {
	return string(rune('A' + k))
}

// sequence takes jobs that each take one unit of time and earn their profit if done by their
// deadline. It returns the job done in each time slot 1, 2, ... (by input index), or -1 for an
// idle slot.
//
// There is at least one job, every deadline is at least 1, and every profit is positive.
func sequence(deadlines, profits []int, t *algoviz.Tracer) []int {
	n := len(deadlines)
	var order []int
	for k := 0; k < n; k++ {
		order = append(order, k)
	}
	// Most profitable first; ties stay in input order, because SortStableFunc is a stable sort.
	slices.SortStableFunc(order, func(i, j int) int { return cmp.Compare(profits[j], profits[i]) })
	var names []string
	for _, k := range order {
		names = append(names, name(k))
	}
	jobs := t.Table("jobs", names, []string{"deadline", "profit", "slot"})
	for row := 0; row < n; row++ {
		jobs.Set(row, deadlineCol, deadlines[order[row]])
		jobs.Set(row, profitCol, profits[order[row]])
	}
	last := slices.Max(deadlines)
	var slotNames []string
	for s := 1; s <= last; s++ {
		slotNames = append(slotNames, strconv.Itoa(s))
	}
	slots := t.Table("slots", []string{"profit"}, slotNames) // an empty slot reads 0

	doneIn := make([]int, last)
	for s := range doneIn {
		doneIn[s] = -1
	}
	total := 0
	for row := 0; row < n; row++ {
		deadline := jobs.Get(row, deadlineCol)
		profit := jobs.Get(row, profitCol)
		// The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
		slot := deadline
		for slot >= 1 && slots.Get(0, slot-1) != 0 {
			slot--
		}
		if slot >= 1 {
			slots.Set(0, slot-1, profit)
			jobs.Set(row, slotCol, slot)
			jobs.Mark(row, profitCol, "path")
			doneIn[slot-1] = order[row]
			total += profit
			t.Set("profit", total)
		} else {
			jobs.Mark(row, profitCol, "rejected") // every slot up to its deadline is taken
		}
	}
	return doneIn
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sequence(input.Get("deadlines").Ints(), input.Get("profits").Ints(), t)
}
