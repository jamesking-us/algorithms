// Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again.
package stoogesort

import "algoviz"

func stoogeSort(a *algoviz.Array, t *algoviz.Tracer) {
	if a.Len() > 0 {
		sort(a, t, 0, a.Len()-1)
	}
	a.Range("part", 0, -1)
	for i := 0; i < a.Len(); i++ {
		a.Mark(i, "done")
	}
}

// sort sorts a[lo..hi].
func sort(a *algoviz.Array, t *algoviz.Tracer, lo, hi int) {
	t.Enter("sort", "lo", lo, "hi", hi)
	a.Range("part", lo, hi)
	if a.Less(hi, lo) {
		a.Swap(lo, hi)
	}
	if hi-lo+1 > 2 {
		third := (hi - lo + 1) / 3
		sort(a, t, lo, hi-third) // first two thirds
		sort(a, t, lo+third, hi) // last two thirds: the largest third is now in place
		sort(a, t, lo, hi-third) // first two thirds again
	}
	t.Exit()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	stoogeSort(t.Array("a", input.Get("values").Ints()), t)
}
