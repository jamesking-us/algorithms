// Longest increasing subsequence, the quadratic way: extend the best run that ends earlier.
package longestincreasingsubsequence

import (
	"slices"

	"algoviz"
)

// solve returns the indices of a longest strictly increasing subsequence of a.
func solve(a *algoviz.Array, t *algoviz.Tracer) []int {
	n := a.Len()
	length := t.Array("length", make([]int, n)) // length[i]: the longest increasing run that ends at a[i]
	previous := make([]int, n)                  // the element before a[i] in that run, or -1 if a[i] starts it
	for i := range previous {
		previous[i] = -1
	}
	longest := 0
	last := -1

	for i := 0; i < n; i++ {
		a.Pointer("i", i)
		best := 1 // a[i] on its own
		for j := 0; j < i; j++ {
			if a.Less(j, i) {
				candidate := length.Get(j) + 1 // put a[i] after the best run ending at a[j]
				if candidate > best {
					best = candidate
					previous[i] = j
				}
			}
		}
		length.Set(i, best)
		if best > longest {
			longest = best
			last = i
		}
	}
	t.Set("longest", longest)

	// Walk back through the links from the end of the longest run.
	var indices []int
	k := last
	for k != -1 {
		a.Mark(k, "path")
		indices = append(indices, k)
		k = previous[k]
	}
	slices.Reverse(indices)
	return indices
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(t.Array("a", input.Get("values").Ints()), t)
}
