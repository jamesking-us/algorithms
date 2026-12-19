// Quicksort with Lomuto partitioning (last element as pivot).
package quicksort

import "algoviz"

func quicksort(a *algoviz.Array, t *algoviz.Tracer) {
	sort(a, t, 0, a.Len()-1)
}

func sort(a *algoviz.Array, t *algoviz.Tracer, lo, hi int) {
	t.Enter("sort", "lo", lo, "hi", hi)
	a.Range("subarray", lo, hi)
	if lo < hi {
		p := partition(a, lo, hi)
		sort(a, t, lo, p-1)
		sort(a, t, p+1, hi)
	} else if lo == hi {
		a.Mark(lo, "done")
	}
	t.Exit()
}

// partition moves everything smaller than the pivot to its left and returns the pivot's index.
func partition(a *algoviz.Array, lo, hi int) int {
	a.Mark(hi, "pivot")
	i := lo
	for j := lo; j < hi; j++ {
		if a.Less(j, hi) {
			a.Swap(i, j)
			i++
		}
	}
	a.Swap(i, hi)
	a.Mark(i, "done")
	return i
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	quicksort(t.Array("a", input.Get("values").Ints()), t)
}
