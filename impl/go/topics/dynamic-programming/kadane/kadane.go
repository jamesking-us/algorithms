// Kadane's algorithm: the contiguous run of values with the largest sum, in one pass.
package kadane

import "algoviz"

// maxSubarray returns the window a[lo..hi] with the largest sum of any non-empty run in a, and
// that sum.
func maxSubarray(a *algoviz.Array, t *algoviz.Tracer) (lo, hi, total int) {
	a.Pointer("i", 0)
	current := a.Get(0) // the largest sum of a run that ends exactly at i
	start := 0          // where that run begins
	a.Pointer("start", start)
	t.Set("current sum", current)
	best := current
	lo = 0
	hi = 0
	a.Range("best window", lo, hi)
	t.Set("best sum", best)

	for i := 1; i < a.Len(); i++ {
		a.Pointer("i", i)
		x := a.Get(i)
		if current < 0 {
			current = x // a run that sums to less than nothing is not worth extending
			start = i
			a.Pointer("start", start)
		} else {
			current += x
		}
		t.Set("current sum", current)
		if current > best {
			best = current
			lo = start
			hi = i
			a.Range("best window", lo, hi)
			t.Set("best sum", best)
		}
	}
	return lo, hi, best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	maxSubarray(t.Array("a", input.Get("values").Ints()), t)
}
