// Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS.
package longestbitonicsubsequence

import (
	"slices"

	"algoviz"
)

// solve returns the indices of a longest subsequence of a that strictly increases and then
// strictly decreases.
func solve(a *algoviz.Array, t *algoviz.Tracer) []int {
	n := a.Len()
	rising := t.Array("rising", make([]int, n))   // rising[i]: the longest increasing run that ends at a[i]
	falling := t.Array("falling", make([]int, n)) // falling[i]: the longest decreasing run that starts at a[i]
	before := make([]int, n)                      // the element before a[i] in its rising run, or -1
	after := make([]int, n)                       // the element after a[i] in its falling run, or -1
	for i := 0; i < n; i++ {
		before[i] = -1
		after[i] = -1
	}

	// From the left: the longest increasing subsequence ending at each element.
	for i := 0; i < n; i++ {
		a.Pointer("i", i)
		best := 1
		for j := 0; j < i; j++ {
			if a.Less(j, i) {
				candidate := rising.Get(j) + 1
				if candidate > best {
					best = candidate
					before[i] = j
				}
			}
		}
		rising.Set(i, best)
	}

	// From the right: the longest decreasing subsequence starting at each element.
	for i := n - 1; i >= 0; i-- {
		a.Pointer("i", i)
		best := 1
		for j := i + 1; j < n; j++ {
			if a.Less(j, i) {
				candidate := falling.Get(j) + 1
				if candidate > best {
					best = candidate
					after[i] = j
				}
			}
		}
		falling.Set(i, best)
	}
	a.Pointer("i", -1)

	// Join them at every possible peak; the peak is counted in both, so subtract one.
	total := t.Array("bitonic", make([]int, n))
	peak := 0
	for i := 0; i < n; i++ {
		up := rising.Get(i)
		down := falling.Get(i)
		total.Set(i, up+down-1)
		if total.Peek(i) > total.Peek(peak) {
			peak = i
		}
	}
	total.Mark(peak, "done")
	a.Mark(peak, "pivot")
	t.Set("longest", total.Peek(peak))

	// Walk back down the rising side and forward down the falling side.
	var indices []int
	k := before[peak]
	for k != -1 {
		a.Mark(k, "path")
		indices = append(indices, k)
		k = before[k]
	}
	slices.Reverse(indices)
	indices = append(indices, peak)
	k = after[peak]
	for k != -1 {
		a.Mark(k, "path")
		indices = append(indices, k)
		k = after[k]
	}
	return indices
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(t.Array("a", input.Get("values").Ints()), t)
}
