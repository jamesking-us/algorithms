// Subset sum: can some of the numbers be chosen so that they add up to the target?
package subsetsum

import (
	"slices"
	"strconv"

	"algoviz"
)

// solve returns the indices of values that add up to target, and false if no subset does.
func solve(values []int, target int, t *algoviz.Tracer) ([]int, bool) {
	n := len(values)
	rowLabels := []string{"none"}
	for _, v := range values {
		rowLabels = append(rowLabels, strconv.Itoa(v))
	}
	var colLabels []string
	for s := 0; s <= target; s++ {
		colLabels = append(colLabels, strconv.Itoa(s))
	}
	dp := t.Table("dp", rowLabels, colLabels)
	dp.Set(0, 0, 1) // choosing nothing adds up to 0
	for s := 1; s <= target; s++ {
		dp.Set(0, s, 0)
	}

	for i := 1; i <= n; i++ {
		value := values[i-1]
		for s := 0; s <= target; s++ {
			reachable := dp.Get(i-1, s) // without this number
			if reachable == 0 && value <= s {
				reachable = dp.Get(i-1, s-value) // with this number
			}
			dp.Set(i, s, reachable)
		}
	}

	if dp.Value(n, target) == 0 {
		t.Note("No subset adds up to the target")
		return nil, false
	}

	// Walk back from the corner: a number is needed only where the cell above holds 0.
	var chosen []int
	s := target
	for i := n; i > 0; i-- {
		if dp.Value(i-1, s) == 1 {
			dp.Mark(i, s, "visited")
		} else {
			dp.Mark(i, s, "path")
			chosen = append(chosen, i-1)
			s -= values[i-1]
		}
	}
	slices.Reverse(chosen)
	return chosen, true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("values").Ints(), input.Get("target").Int(), t)
}
