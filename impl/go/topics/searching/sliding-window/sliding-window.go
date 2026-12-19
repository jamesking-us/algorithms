// Sliding window: the largest sum of k consecutive values, in one pass.
package slidingwindow

import "algoviz"

// maxWindowSum returns the largest sum of any k consecutive values. It requires 1 <= k <= a.Len().
func maxWindowSum(a *algoviz.Array, t *algoviz.Tracer, k int) int {
	t.Set("k", k)
	a.Range("window", 0, k-1)
	total := 0
	for i := 0; i < k; i++ {
		total += a.Get(i)
	}
	t.Set("sum", total)
	best := total
	bestStart := 0
	t.Set("best", best)
	a.Pointer("best", bestStart)

	for right := k; right < a.Len(); right++ {
		left := right - k + 1
		total += a.Get(right)    // this value enters the window
		total -= a.Get(left - 1) // this value leaves it
		a.Range("window", left, right)
		t.Set("sum", total)
		if total > best {
			best = total
			bestStart = left
			t.Set("best", best)
			a.Pointer("best", bestStart)
		}
	}

	a.Range("window", bestStart, bestStart+k-1)
	for i := bestStart; i < bestStart+k; i++ {
		a.Mark(i, "path")
	}
	return best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	maxWindowSum(t.Array("a", input.Get("values").Ints()), t, input.Get("k").Int())
}
