// 0/1 knapsack: the most valuable set of items that fits, where each item is taken or left.
package knapsack01

import (
	"slices"
	"strconv"

	"algoviz"
)

// solve returns the indices of a most valuable set of items whose total weight fits in capacity.
func solve(weights, values []int, capacity int, t *algoviz.Tracer) []int {
	n := len(weights)
	rowLabels := []string{"none"}
	for k := 0; k < n; k++ {
		rowLabels = append(rowLabels, "w"+strconv.Itoa(weights[k])+" v"+strconv.Itoa(values[k]))
	}
	var colLabels []string
	for c := 0; c <= capacity; c++ {
		colLabels = append(colLabels, strconv.Itoa(c))
	}
	dp := t.Table("dp", rowLabels, colLabels)
	for c := 0; c <= capacity; c++ {
		dp.Set(0, c, 0) // with no items to choose from, the knapsack is worth nothing
	}

	for i := 1; i <= n; i++ {
		weight := weights[i-1]
		value := values[i-1]
		for c := 0; c <= capacity; c++ {
			skip := dp.Get(i-1, c)
			if weight > c {
				dp.Set(i, c, skip) // the item does not fit
			} else {
				rest := dp.Get(i-1, c-weight)
				dp.Set(i, c, max(skip, rest+value))
			}
		}
	}
	t.Set("best value", dp.Value(n, capacity))

	// Walk back from the corner: a value that differs from the one above means the item was taken.
	var taken []int
	c := capacity
	for i := n; i > 0; i-- {
		if dp.Value(i, c) != dp.Value(i-1, c) {
			dp.Mark(i, c, "path")
			taken = append(taken, i-1)
			c -= weights[i-1]
		} else {
			dp.Mark(i, c, "visited")
		}
	}
	slices.Reverse(taken)
	return taken
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("weights").Ints(), input.Get("values").Ints(), input.Get("capacity").Int(), t)
}
