// Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like.
package unboundedknapsack

import (
	"strconv"
	"strings"

	"algoviz"
)

// solve returns the items, by index and with repeats, of a most valuable load whose total weight
// fits in capacity.
func solve(weights, values *algoviz.Array, capacity int, t *algoviz.Tracer) []int {
	n := weights.Len()
	best := t.Array("best", make([]int, capacity+1)) // best[c]: the most value that fits in capacity c

	for c := 1; c <= capacity; c++ {
		best.Pointer("capacity", c)
		top := 0 // leave the knapsack empty
		for k := 0; k < n; k++ {
			weight := weights.Get(k)
			if weight <= c {
				rest := best.Get(c - weight) // fill what is left after one copy of item k
				value := values.Get(k)
				if rest+value > top {
					top = rest + value
				}
			}
		}
		best.Set(c, top)
	}
	best.Pointer("capacity", -1)
	t.Set("best value", best.Peek(capacity))

	// Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
	var taken []int
	c := capacity
	for c > 0 {
		found := -1
		for k := 0; k < n; k++ {
			weight := weights.Peek(k)
			if weight <= c && best.Peek(c-weight)+values.Peek(k) == best.Peek(c) {
				found = k
				break
			}
		}
		if found == -1 {
			break // nothing fits in what is left
		}
		best.Mark(c, "path")
		weights.Mark(found, "path")
		values.Mark(found, "path")
		taken = append(taken, found)
		c -= weights.Peek(found)
	}
	if c > 0 {
		t.Set("left empty", c)
	}
	var names []string
	for _, k := range taken {
		names = append(names, strconv.Itoa(k))
	}
	t.Set("items", strings.Join(names, ", "))
	return taken
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	weights := t.Array("weights", input.Get("weights").Ints())
	values := t.Array("values", input.Get("values").Ints())
	solve(weights, values, input.Get("capacity").Int(), t)
}
