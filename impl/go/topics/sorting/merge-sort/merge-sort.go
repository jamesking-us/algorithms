// Top-down merge sort with one auxiliary array.
package mergesort

import "algoviz"

func mergeSort(a *algoviz.Array, t *algoviz.Tracer) {
	aux := t.Array("aux", a.Values()) // scratch space: each merge overwrites the part it uses
	sort(a, aux, t, 0, a.Len()-1)
	a.Range("subarray", 0, -1)
	aux.Range("left run", 0, -1)
	aux.Range("right run", 0, -1)
	if a.Len() == 1 {
		a.Mark(0, "done")
	}
}

func sort(a, aux *algoviz.Array, t *algoviz.Tracer, lo, hi int) {
	t.Enter("sort", "lo", lo, "hi", hi)
	if lo < hi {
		mid := lo + (hi-lo)/2
		sort(a, aux, t, lo, mid)
		sort(a, aux, t, mid+1, hi)
		merge(a, aux, lo, mid, hi)
	}
	t.Exit()
}

// merge merges the sorted runs a[lo..mid] and a[mid+1..hi] into one sorted run.
func merge(a, aux *algoviz.Array, lo, mid, hi int) {
	last := lo == 0 && hi == a.Len()-1 // the last merge puts every value in its final position
	a.Range("subarray", lo, hi)
	aux.Range("left run", lo, mid)
	aux.Range("right run", mid+1, hi)
	for k := lo; k <= hi; k++ {
		aux.Set(k, a.Get(k))
	}
	i := lo
	j := mid + 1
	for k := lo; k <= hi; k++ {
		// Take from the right run only if its value is strictly smaller, so equal values keep their order.
		if i > mid || (j <= hi && aux.Less(j, i)) {
			a.Set(k, aux.Get(j))
			j++
		} else {
			a.Set(k, aux.Get(i))
			i++
		}
		if last {
			a.Mark(k, "done")
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	mergeSort(t.Array("a", input.Get("values").Ints()), t)
}
