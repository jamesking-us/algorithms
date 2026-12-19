// Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first.
package fractionalknapsack

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

const weightCol, valueCol, takenCol = 0, 1, 2 // the columns of the table

// name names items A, B, C, ... in input order.
func name(k int) string {
	return string(rune('A' + k))
}

// fractionalKnapsack returns the weight taken of each item, and the value of what was taken.
// Weights are positive.
func fractionalKnapsack(weights, values []int, capacity int, t *algoviz.Tracer) ([]int, float64) {
	n := len(weights)
	var order []int
	for k := 0; k < n; k++ {
		order = append(order, k)
	}
	// Best first; equal ratios stay in input order, because SortStableFunc is a stable sort.
	// Item i comes first when values[i] / weights[i] > values[j] / weights[j]. Multiplying both sides
	// by the two weights compares the same thing with nothing rounded.
	slices.SortStableFunc(order, func(i, j int) int {
		return cmp.Compare(values[j]*weights[i], values[i]*weights[j])
	})
	var names []string
	for _, k := range order {
		names = append(names, name(k))
	}
	table := t.Table("items", names, []string{"w", "v", "take"})
	for row := 0; row < n; row++ {
		table.Set(row, weightCol, weights[order[row]])
		table.Set(row, valueCol, values[order[row]])
	}

	taken := make([]int, n)
	total := 0.0
	room := capacity
	t.Set("room", room)
	for row := 0; row < n; row++ {
		k := order[row]
		weight := table.Get(row, weightCol)
		take := min(weight, room)
		taken[k] = take
		table.Set(row, takenCol, take)
		if take == 0 {
			table.Mark(row, takenCol, "rejected") // the knapsack is already full
			continue
		}
		table.Mark(row, takenCol, "path")
		if take < weight {
			t.Note("Item " + name(k) + " does not fit whole: take " + strconv.Itoa(take) + " of its " +
				strconv.Itoa(weight) + ", and the same share of its value")
		}
		total += float64(values[k]) * float64(take) / float64(weight)
		room -= take
		t.Set("room", room)
		t.Set("total value", total)
	}
	return taken, total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	fractionalKnapsack(input.Get("weights").Ints(), input.Get("values").Ints(), input.Get("capacity").Int(), t)
}
